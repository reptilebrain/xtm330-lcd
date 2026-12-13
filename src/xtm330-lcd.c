#define _DEFAULT_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/statvfs.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define SENSOR "/sys/bus/i2c/devices/0-002d/"
#ifndef FAN_ALARM
#define FAN_ALARM SENSOR "fan1_alarm"
#endif
#define WIDTH 20
#define PAGES 4

static int fd, verbose, page, light = 1, led, timeout = 30, interval = 10;
static int order[PAGES] = {0, 1, 2, 3}, count_pages = PAGES, position;
static int blink, mode; /* 0 = timed, 1 = always on, 2 = always off */

static int set_pages(const char *s)
{
    int mask = 0;
    count_pages = 0;
    for (; *s; s++) {
        if (*s == '-') continue;
        int n = *s - '0';
        if (n < 0 || n >= PAGES || (mask & (1 << n))) return -1;
        mask |= 1 << n;
        order[count_pages++] = n;
    }
    if (!count_pages) return -1;
    page = order[0];
    return 0;
}

static void step(int delta)
{
    position = (position + count_pages + delta) % count_pages;
    page = order[position];
}

static const char *wan = "port0", *lan = "br-lan";
static volatile sig_atomic_t stopping;
static int64_t dark_at, rotate_at, refresh_at;
static unsigned char rx[128];
static size_t used;
static int listener = -1, client = -1, last_key, remote_key, test_led;
static int64_t key_at, test_until;
#ifndef PANEL_SOCKET
#define PANEL_SOCKET "/var/run/xtm330-lcd.sock"
#define DEVICE_ONLY
#endif
static const struct sockaddr_un addr = {.sun_family = AF_UNIX, .sun_path = PANEL_SOCKET};
static const char *const actions[] = {
    "status", "up", "down", "left", "right", "on", "off", "green", "red", "reset"
};

static void stop(int sig) { stopping = sig; }

static int64_t now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static uint16_t crc(const unsigned char *p, size_t n)
{
    uint16_t c = 0xffff;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++)
            c = (c >> 1) ^ ((c & 1) ? 0x8408 : 0);
    }
    return c ^ 0xffff;
}

#ifndef MENU_IDLE_MS
#define MENU_IDLE_MS 30000
#endif

enum item {
    ROOT, OVERVIEW, NETWORK, SYSTEM, COOLING, DISPLAY, ABOUT,
    WAN, LAN, PORTS, TRAFFIC, CPU, UPTIME, STORAGE,
    TEMPS, FAN, PWM, BACKLIGHT, ROTATION, STATUS_LED,
    PORT0, PORT1, PORT2, PORT3, PORT4, PORT5, PORT6
};

/* Row IDs are twice the original item number, plus one for its second line.
 * Labels and literals are data only. No path, command or printf format comes
 * from the saved menu. */
#define MAX_ITEMS 48
#define LEVELS 4
#define MENU_BYTES 3072
static const char default_menu[] =
    "0|Overview|2|3;0|Network;1|WAN|14|15;1|LAN|16|17;1|Ports;2|Port 0|40|41;2|Port 1|42|43;2|Port 2|44|45;2|Port 3|46|47;2|Port 4|48|49;2|Port 5|50|51;2|Port 6|52|53;1|WAN traffic|20|21;0|System;1|CPU & RAM|22|23;1|Uptime|24|25;1|Storage|26|27;0|Cooling;1|Temperatures|28|29;1|Fan speed|30|31;1|PWM|32|33;0|Display;1|Backlight|34|35;1|Rotation|36|37;1|Status LED|38|39;0|About|12|13";
struct entry {
    const char *name, *text[2];
    int row[2], parent, first, last, prev, next, count, ordinal;
};
static struct entry tree[MAX_ITEMS+1];
static char menu_data[MENU_BYTES+1];

static int safe_text(const char *s, size_t limit)
{
    if (!s || strlen(s) > limit) return 0;
    for (; *s; s++)
        if (*s < 32 || *s > 126 || strchr("\"\\;|", *s)) return 0;
    return 1;
}

static int row_spec(struct entry *item, int i, const char *s)
{
    if (!s) return 0;
    if (*s == '=') {
        item->text[i] = s+1;
        return safe_text(s+1, WIDTH);
    }
    if (!*s || strlen(s) > 2 || strspn(s,"0123456789") != strlen(s)) return 0;
    int id = atoi(s), source = id/2;
    if (source < OVERVIEW || source > PORT6 || source == NETWORK ||
        source == SYSTEM || source == COOLING || source == DISPLAY || source == PORTS)
        return 0;
    item->row[i] = id;
    return 1;
}

static int load_menu(const char *spec)
{
    if (!spec || !*spec || strlen(spec) > MENU_BYTES) return 0;
    memset(tree, 0, sizeof(tree));
    tree[ROOT].name = "Main menu";
    strcpy(menu_data, spec);
    int parents[LEVELS+1] = {0}, count = 0, max_depth = 0;
    char *rest = menu_data, *record;
    while ((record = strsep(&rest, ";"))) {
        char *depth = strsep(&record, "|"), *name = strsep(&record, "|");
        if (strlen(depth) != 1 || *depth < '0' || *depth >= '0'+LEVELS ||
            !safe_text(name, 18) || !name[strspn(name, " ")] || count >= MAX_ITEMS) return 0;
        int level = *depth-'0';
        if (level > max_depth) return 0;
        int id = ++count;
        struct entry *item = &tree[id], *parent = &tree[parents[level]];
        item->name = name;
        item->parent = parents[level];
        item->ordinal = ++parent->count;
        if (parent->last) tree[parent->last].next = id;
        else parent->first = id;
        item->prev = parent->last;
        parent->last = id;
        max_depth = level;
        if (!record) {
            if (level == LEVELS-1 || strlen(name) > 13) return 0;
            parents[++max_depth] = id;
        } else {
            for (int i=0; i<2; i++)
                if (!row_spec(item, i, strsep(&record, "|"))) return 0;
            if (record) return 0;
        }
    }
    for (int i=1; i<=count; i++)
        if (!tree[i].first && !tree[i].row[0] && !tree[i].text[0]) return 0;
    return count > 0;
}

static int in_menu, cursor, detail;
static int64_t traffic_at;
static void navigate(int k)
{
    if (!in_menu) {
        if (k == 8) {
            in_menu = 1;
            cursor = tree[ROOT].first;
            detail = 0;
        } else if (k != 4) {
            step(k == 1 ? -1 : 1);
        }
        return;
    }
    int group = tree[cursor].parent;
    if (k == 4) {
        if (detail) detail = 0;
        else if (group == ROOT) in_menu = 0;
        else cursor = group;
    } else if (k == 8) {
        if (tree[cursor].first) cursor = tree[cursor].first;
        else detail = 1;
    } else {
        int next = k == 1 ? tree[cursor].prev : tree[cursor].next;
        cursor = next ? next : (k == 1 ? tree[group].last : tree[group].first);
        if (tree[cursor].first) detail = 0;
    }
    if (!detail || (tree[cursor].row[0]/2 != TRAFFIC && tree[cursor].row[1]/2 != TRAFFIC)) traffic_at = 0;
}

static void key(unsigned char k, int remote)
{
    if (k != 1 && k != 2 && k != 4 && k != 8) return;
    last_key = k;
    remote_key = remote;
    key_at = now();
    navigate(k);
    light = 1;
    dark_at = now() + timeout * 1000;
    rotate_at = now() + (timeout > interval ? timeout : interval) * 1000;
    refresh_at = 0;
    if (verbose) fprintf(stderr, "key %u page %d\n", k, page);
}

/* Consume complete packets, including asynchronous keys between replies. */
static int receive(int wait, int expected, const unsigned char *data, size_t len)
{
    struct pollfd p = {fd, POLLIN, 0};
    int r = poll(&p, 1, wait);
    if (r < 0 && errno == EINTR) return 0;
    if (r <= 0) return r;
    if (!(p.revents & POLLIN)) return -1;
    ssize_t n = read(fd, rx + used, sizeof(rx) - used);
    if (n <= 0) return -1;
    used += n;
    int ack = 0;
    while (used >= 2) {
        size_t size = rx[1] + 4;
        if (size <= 29 && used < size) break;
        if (size > 29 || crc(rx, size - 2) != (rx[size-2] | rx[size-1] << 8)) {
            size = 1;
        } else if (rx[0] == 0x80 && rx[1] == 1) {
            key(rx[2], 0);
        } else if (rx[0] == expected && rx[1] == len &&
                   (!len || !memcmp(rx + 2, data, len))) {
            ack = 1;
        }
        used -= size;
        memmove(rx, rx + size, used);
    }
    return ack;
}

static int command(int cmd, const void *data, size_t len)
{
    unsigned char b[24] = {cmd, len};
    if (len > WIDTH) return -1;
    memcpy(b + 2, data, len);
    uint16_t sum = crc(b, len + 2);
    b[len+2] = sum & 255;
    b[len+3] = sum >> 8;
    for (int attempt = 0; attempt < 2; attempt++) {
        size_t pos = 0;
        while (pos < len + 4) {
            ssize_t n = write(fd, b + pos, len + 4 - pos);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return -1;
            pos += n;
        }
        int64_t end = now() + 400;
        int ms;
        while ((ms = (int)(end - now())) > 0) {
            int r = receive(ms, cmd == 32 ? 32 : cmd | 64, data, cmd == 32 ? 0 : len);
            if (r) return r < 0 ? -1 : 0;
        }
        used = 0;
    }
    fprintf(stderr, "No valid reply for command 0x%02x\n", cmd);
    return -1;
}

static int lights(int color, int speed, int on)
{
    unsigned char data[] = {color, speed, on};
    return command(32, data, sizeof(data));
}

static long number(const char *path)
{
    long value;
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int ok = fscanf(f, "%ld", &value);
    fclose(f);
    return ok == 1 ? value : -1;
}

static void address(const char *name, char *out)
{
    struct ifaddrs *list;
    strcpy(out, "--");
    if (getifaddrs(&list)) return;
    for (struct ifaddrs *i = list; i; i = i->ifa_next) {
        if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && !strcmp(i->ifa_name, name)) {
            struct sockaddr_in *a = (struct sockaddr_in *)i->ifa_addr;
            inet_ntop(AF_INET, &a->sin_addr, out, INET_ADDRSTRLEN);
            break;
        }
    }
    freeifaddrs(list);
}

static void sample(char cpu[8], char ram[8])
{
    static unsigned long long last_total, last_idle;
    unsigned long long u, n, s, i, w, irq, soft, steal;
    FILE *f = fopen("/proc/stat", "r");
    if (f && fscanf(f, "cpu %llu %llu %llu %llu %llu %llu %llu %llu",
                    &u,&n,&s,&i,&w,&irq,&soft,&steal) == 8) {
        unsigned long long total = u+n+s+i+w+irq+soft+steal, idle = i+w;
        if (last_total && total > last_total && idle >= last_idle &&
            idle-last_idle <= total-last_total) {
            unsigned pct = 100 - 100 * (idle-last_idle) / (total-last_total);
            snprintf(cpu, 8, "%u%%", pct % 101);
        }
        last_total = total;
        last_idle = idle;
    }
    if (f) fclose(f);
    f = fopen("/proc/meminfo", "r");
    char line[128];
    long total = 0, avail = -1;
    while (f && fgets(line, sizeof(line), f)) {
        if (sscanf(line, "MemTotal: %ld", &total) == 1) continue;
        if (sscanf(line, "MemAvailable: %ld", &avail) == 1) break;
    }
    if (f) fclose(f);
    if (total > 0 && avail >= 0 && avail <= total)
        snprintf(ram, 8, "%u%%", (unsigned)(100LL*(total-avail)/total) % 101);
}

static int counter(const char *dir, unsigned long long *value)
{
    char path[128];
    if (strchr(wan, '/') || strlen(wan) >= 16) return 0;
    snprintf(path, sizeof(path), "/sys/class/net/%s/statistics/%s_bytes", wan, dir);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int ok = fscanf(f, "%llu", value) == 1;
    fclose(f);
    return ok;
}

static void traffic(char a[80], char b[80])
{
    static unsigned long long last_rx, last_tx;
    unsigned long long rx, tx;
    int64_t t = now();
    strcpy(a, "WAN traffic");
    if (!counter("rx", &rx) || !counter("tx", &tx)) {
        strcpy(b, "Unavailable");
        traffic_at = 0;
        return;
    }
    if (traffic_at && t > traffic_at && rx >= last_rx && tx >= last_tx) {
        snprintf(a, 80, "RX %llu kbit/s", (rx-last_rx)*8/(t-traffic_at));
        snprintf(b, 80, "TX %llu kbit/s", (tx-last_tx)*8/(t-traffic_at));
    } else strcpy(b, "Sampling...");
    traffic_at = t;
    last_rx = rx;
    last_tx = tx;
}

static void port_info(int n, char a[80], char b[80])
{
    char path[80], duplex[10] = "--";
    snprintf(a, 80, "Port %d", n);
    snprintf(path, sizeof(path), "/sys/class/net/port%d/carrier", n);
    long link = number(path);
    if (link != 1) {
        strcpy(b, link == 0 ? "No link" : "Unavailable");
        return;
    }
    snprintf(path, sizeof(path), "/sys/class/net/port%d/speed", n);
    long speed = number(path);
    snprintf(path, sizeof(path), "/sys/class/net/port%d/duplex", n);
    FILE *f = fopen(path, "r");
    if (f) {
        if (fscanf(f, "%9s", duplex) != 1) strcpy(duplex, "--");
        fclose(f);
    }
    if (speed > 0) snprintf(b, 80, "%ld Mbit/s %s", speed, duplex);
    else strcpy(b, "Link up");
}

static void source_rows(int source, char a[80], char b[80], const char *cpu, const char *ram)
{
    static const char *const titles[] = {
        [OVERVIEW]="Overview", [WAN]="WAN", [LAN]="LAN", [UPTIME]="Uptime",
        [FAN]="Fan speed", [BACKLIGHT]="Backlight", [ROTATION]="Rotation", [STATUS_LED]="Status LED"
    };
    strcpy(a, source <= STATUS_LED && titles[source] ? titles[source] : "--");
    strcpy(b, "Unavailable");
    switch (source) {
    case OVERVIEW: {
        long t5 = number(SENSOR "temp5_input"), t6 = number(SENSOR "temp6_input");
        long rpm = number(SENSOR "fan1_input");
        if (t5 >= 0 && t6 >= 0) snprintf(a, 80, "Temp %ld C / %ld C", t5/1000, t6/1000);
        if (rpm >= 0) snprintf(b, 80, "Fan %ld RPM", rpm);
        break;
    }
    case WAN: case LAN:
        snprintf(a, 80, "%s %.15s", titles[source], source == WAN ? wan : lan);
        address(source == WAN ? wan : lan, b);
        break;
    case TRAFFIC: traffic(a, b); break;
    case CPU:
        snprintf(a, 80, "CPU %s", cpu);
        snprintf(b, 80, "RAM %s", ram);
        break;
    case UPTIME: {
        long t = number("/proc/uptime");
        if (t >= 0) snprintf(b, 80, "%ldd %02ld:%02ld:%02ld", t/86400,t/3600%24,t/60%60,t%60);
        break;
    }
    case STORAGE: {
        struct statvfs fs;
        strcpy(a, "Overlay used / total");
        if (statvfs("/overlay", &fs) == 0 && fs.f_blocks >= fs.f_bfree) {
            unsigned long long unit = fs.f_frsize;
            snprintf(b, 80, "%llu / %llu MiB", (fs.f_blocks-fs.f_bfree)*unit/1048576,
                     fs.f_blocks*unit/1048576);
        }
        break;
    }
    case TEMPS: {
        long t5 = number(SENSOR "temp5_input"), t6 = number(SENSOR "temp6_input");
        strcpy(a, "Temp 5: --");
        strcpy(b, "Temp 6: --");
        if (t5 >= 0) snprintf(a, 80, "Temp 5: %ld C", t5/1000);
        if (t6 >= 0) snprintf(b, 80, "Temp 6: %ld C", t6/1000);
        break;
    }
    case FAN: {
        long rpm = number(SENSOR "fan1_input"), alarm = number(FAN_ALARM);
        if (rpm >= 0) snprintf(a, 80, "Fan 1: %ld RPM", rpm);
        strcpy(b, alarm == 1 ? "Alarm active" : alarm == 0 ? "Alarm clear" : "Alarm unavailable");
        break;
    }
    case PWM: {
        long value = number(SENSOR "pwm1");
        strcpy(a, "PWM1 duty cycle");
        if (value >= 0 && value <= 255) snprintf(b, 80, "%ld/255  %ld%%", value, (value*100+127)/255);
        break;
    }
    case BACKLIGHT:
        if (mode) strcpy(b, mode == 1 ? "Always on" : "Always off");
        else if (timeout) snprintf(b, 80, "Auto: %d s", timeout);
        else strcpy(b, "Auto: no timeout");
        break;
    case ROTATION:
        if (interval) snprintf(b, 80, "%d pages / %d s", count_pages, interval);
        else strcpy(b, "Manual");
        break;
    case STATUS_LED: {
        const char *colors[] = {"Off", "Green", "Red", "Fan 1 alarm"};
        snprintf(b, 80, "%s%s", colors[led], !led || !blink ? "" : blink == 25 ? " fast" : " slow");
        break;
    }
    case ABOUT:
        strcpy(a, "WatchGuard XTM 330");
        strcpy(b, "xtm330-lcd v0.8.0");
        break;
    default: port_info(source-PORT0, a, b); break;
    }
}

static void menu_rows(char a[80], char b[80], const char *cpu, const char *ram)
{
    const struct entry *item = &tree[cursor], *group = &tree[item->parent];
    if (!detail) {
        snprintf(a, 80, "%s  %d/%d", group->name, item->ordinal, group->count);
        snprintf(b, 80, "> %s", item->name);
        return;
    }
    char values[2][80], *out[] = {a,b};
    int cached = -1;
    for (int i=0; i<2; i++) {
        if (item->text[i]) {
            strcpy(out[i], item->text[i]);
            continue;
        }
        int source = item->row[i]/2;
        if (source != cached) source_rows(source, values[0], values[1], cpu, ram);
        cached = source;
        strcpy(out[i], values[item->row[i]%2]);
    }
}

static void render(char a[80], char b[80])
{
    static char cpu[8] = "--", ram[8] = "--";
    sample(cpu, ram);
    if (in_menu) {
        menu_rows(a, b, cpu, ram);
        return;
    }
    if (page == 0) {
        strcpy(a, " WatchGuard XTM 330");
        strcpy(b, "      OpenWrt");
        FILE *f = fopen("/etc/openwrt_release", "r");
        char line[128], ver[13];
        while (f && fgets(line, sizeof(line), f))
            if (sscanf(line, "DISTRIB_RELEASE='%12[^']'", ver) == 1)
                snprintf(b, 80, "  OpenWrt %s", ver);
        if (f) fclose(f);
    } else if (page == 1) {
        long t1 = number(SENSOR "temp5_input"), t2 = number(SENSOR "temp6_input");
        long fan = number(SENSOR "fan1_input"), pwm = number(SENSOR "pwm1");
        strcpy(a, "Temp unavailable");
        if (t1 >= 0 && t2 >= 0)
            snprintf(a, 80, "Temp %ld C / %ld C", t1/1000, t2/1000);
        strcpy(b, "Fan unavailable");
        if (fan >= 0 && pwm >= 0 && pwm <= 255)
            snprintf(b, 80, "Fan %ld RPM %ld%%", fan, (pwm*100+127)/255);
    } else if (page == 2) {
        char ip[INET_ADDRSTRLEN];
        address(wan, ip);
        snprintf(a, 80, "WAN: %s", ip);
        address(lan, ip);
        snprintf(b, 80, "LAN: %s", ip);
    } else {
        long t = number("/proc/uptime");
        snprintf(a, 80, "CPU %-4s RAM %s", cpu, ram);
        if (t < 0) strcpy(b, "Uptime unavailable");
        else snprintf(b, 80, "Up %ldd %02ld:%02ld:%02ld", t/86400, t/3600%24, t/60%60, t%60);
    }
}

/* Only the daemon touches ttyS1. The local client exchanges one bounded
 * request/reply pair with it over a private Unix socket. */
static int panel_client(const char *action)
{
    unsigned char id = 0;
    while (id < sizeof(actions)/sizeof(actions[0]) && strcmp(actions[id], action)) id++;
    if (id == sizeof(actions)/sizeof(actions[0])) return 2;
    int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0);
    if (s < 0 || connect(s, (const struct sockaddr *)&addr, sizeof(addr)) ||
        send(s, &id, 1, MSG_NOSIGNAL) != 1) return 1;
    struct pollfd p = {s, POLLIN, 0};
    if (poll(&p, 1, 1500) != 1) return 1;
    char buf[384];
    ssize_t n = recv(s, buf, sizeof(buf)-1, 0);
    if (n <= 0) return 1;
    buf[n] = 0;
    puts(buf);
    close(s);
    return 0;
}

static int panel_open(void)
{
    struct stat st;
    if (lstat(addr.sun_path, &st) == 0) {
        if (!S_ISSOCK(st.st_mode) || st.st_uid != geteuid()) return -1;
        if (unlink(addr.sun_path)) return -1;
    }
    int s = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0);
    if (s < 0) return -1;
    mode_t mask = umask(0177);
    int rc = bind(s, (const struct sockaddr *)&addr, sizeof(addr));
    umask(mask);
    if (rc || listen(s, 4)) { close(s); return -1; }
    return s;
}

static void panel_accept(void)
{
    int s = accept(listener, NULL, NULL);
    if (s < 0) return;
    struct pollfd p = {s, POLLIN, 0};
    unsigned char msg[2];
    if (poll(&p, 1, 50) != 1 || recv(s, msg, sizeof(msg), MSG_DONTWAIT) != 1 ||
        msg[0] >= sizeof(actions)/sizeof(actions[0])) {
        close(s);
        return;
    }
    int id = msg[0];
    if (id >= 1 && id <= 4) key(1 << (id-1), 1);
    if (id == 5 || id == 6) {
        light = id == 5;
        dark_at = now() + timeout * 1000;
    }
    if (id >= 7) {
        test_led = id == 7 ? 1 : id == 8 ? 2 : 0;
        test_until = now() + 5000;
    }
    client = s;
}

static void panel_reply(char rows[2][WIDTH], int shown, int color, int lit, int speed, const char *menu, const char *selection, int opened)
{
    char buf[384], text[2][WIDTH+1];
    for (int j = 0; j < 2; j++) {
        for (int i = 0; i < WIDTH; i++) {
            unsigned char c = rows[j][i];
            text[j][i] = c < 32 || c > 126 || c == '"' || c == '\\' ? '?' : c;
        }
        text[j][WIDTH] = 0;
    }
    int n = snprintf(buf, sizeof(buf),
        "{\"online\":true,\"rows\":[\"%s\",\"%s\"],\"page\":%d,\"light\":%d,"
        "\"led\":%d,\"testing\":%d,\"key\":%d,\"remote\":%d,\"rotation\":%d,\"blink\":%d,\"mode\":%d,\"menu\":\"%s\",\"selection\":\"%s\",\"detail\":%d}",
        text[0], text[1], shown, lit, color, !!test_led,
        now() - key_at < 3000 ? last_key : 0, remote_key, interval, speed, mode, menu, selection, opened);
    if (n > 0 && (size_t)n < sizeof(buf))
        send(client, buf, n, MSG_NOSIGNAL | MSG_DONTWAIT);
    close(client);
    client = -1;
}

static int run(void)
{
    char old[2][WIDTH] = {{0}};
    int previous = -1, color = -1, shown = -1, speed = -1, automatic = 0;
    int64_t alarm_at = 0;
    const char *menu = "", *selection = "";
    int opened = 0;
    dark_at = now() + timeout * 1000;
    rotate_at = now() + interval * 1000;
    while (!stopping) {
        int64_t t = now();
        if (in_menu && t - key_at >= MENU_IDLE_MS) {
            in_menu = 0;
            traffic_at = 0;
            rotate_at = t + interval * 1000;
            refresh_at = 0;
        }
        if (!in_menu && interval && t >= rotate_at) {
            step(1);
            rotate_at = t + interval * 1000;
            refresh_at = 0;
        }
        if (mode) light = mode == 1;
        else if (timeout && t >= dark_at) light = 0;
        if (led == 3 && t >= alarm_at) {
            long alarm = number(FAN_ALARM);
            automatic = alarm == 0 ? 1 : alarm == 1 ? 2 : 0;
            alarm_at = t + 2000;
        }
        if (test_led && t >= test_until) test_led = 0;
        int next_color = test_led ? test_led : led == 3 ? automatic : led;
        int next_speed = test_led || !next_color ? 0 : blink;
        if (light != previous || color != next_color || speed != next_speed) {
            int wanted = light;
            if (lights(next_color, next_speed, wanted)) return 1;
            speed = next_speed;
            color = next_color;
            previous = wanted;
        }
        if (t >= refresh_at) {
            refresh_at = t + 2000;
            char rows[2][80];
            shown = page;
            menu = in_menu ? tree[tree[cursor].parent].name : "";
            selection = in_menu ? tree[cursor].name : "";
            opened = in_menu && detail;
            render(rows[0], rows[1]);
            for (int j = 0; j < 2; j++) {
                char line[WIDTH];
                memset(line, ' ', WIDTH);
                memcpy(line, rows[j], strnlen(rows[j], WIDTH));
                if (!memcmp(old[j], line, WIDTH)) continue;
                if (command(7+j, line, WIDTH)) return 1;
                memcpy(old[j], line, WIDTH);
                if (verbose) fprintf(stderr, "%d |%.*s|\n", j+1, WIDTH, line);
            }
        }
        if (client >= 0) panel_reply(old, shown, color, previous, speed, menu, selection, opened);
        if (stopping || !refresh_at) continue;
        struct pollfd fds[] = {{fd, POLLIN, 0}, {listener, POLLIN, 0}};
        int count = poll(fds, 2, 200);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) return 1;
        if (fds[0].revents && receive(0, -1, NULL, 0) < 0) return 1;
        if (fds[1].revents & POLLIN) panel_accept();
    }
    return 0;
}

static int seconds(const char *s, int max)
{
    char *end;
    long v = strtol(s, &end, 10);
    if (!*s || *end || v < 0 || v > max) {
        fprintf(stderr, "Invalid setting: %s\n", s);
        exit(2);
    }
    return v;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--check-menu")) return load_menu(argv[2]) ? 0 : 2;
    if (argc == 3 && !strcmp(argv[1], "--panel")) return panel_client(argv[2]);
    const char *device = "/dev/ttyS1";
    const char *spec = default_menu;
    int opt;
    while ((opt = getopt(argc, argv, "d:t:r:w:l:g:b:m:p:M:v")) != -1) {
        switch (opt) {
        case 'd': device = optarg; break;
        case 't': timeout = seconds(optarg, 86400); break;
        case 'r': interval = seconds(optarg, 86400); break;
        case 'w': wan = optarg; break;
        case 'l': lan = optarg; break;
        case 'g': led = seconds(optarg, 3); break;
        case 'b':
            blink = seconds(optarg, 100);
            if (blink && blink != 25 && blink != 100) return 2;
            break;
        case 'm': mode = seconds(optarg, 2); break;
        case 'p': if (set_pages(optarg)) return 2; break;
        case 'M': spec = *optarg ? optarg : default_menu; break;
        case 'v': verbose = 1; break;
        default: return 2;
        }
    }
    if (mode) timeout = 0;
    if (!load_menu(spec)) {
        fprintf(stderr, "Invalid LCD menu, using built-in menu\n");
        if (!load_menu(default_menu)) return 2;
    }
    if (optind != argc || (strcmp(device, "/dev/ttyS1") && strncmp(device, "/dev/pts/", 9)))
        return 2;
    struct termios saved, raw;
    signal(SIGTERM, stop);
    signal(SIGINT, stop);
    signal(SIGHUP, stop);
    fd = open(device, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0 || flock(fd, LOCK_EX | LOCK_NB) || tcgetattr(fd, &saved)) {
        perror(device);
        return 1;
    }
    raw = saved;
    cfmakeraw(&raw);
    raw.c_cflag &= ~(CRTSCTS | CSTOPB);
    raw.c_cflag |= CLOCAL | CREAD;
    raw.c_iflag &= ~(IXON | IXOFF | IXANY);
    cfsetispeed(&raw, B19200);
    cfsetospeed(&raw, B19200);
    if (tcsetattr(fd, TCSANOW, &raw)) { perror("tcsetattr"); return 1; }
    int result = 1;
    if (!command(0, "LCD", 3)) {
#ifdef DEVICE_ONLY
        if (!strcmp(device, "/dev/ttyS1"))
#endif
        {
            listener = panel_open();
            if (listener < 0) perror("panel socket");
        }
        result = run();
        if (client >= 0) close(client);
        if (listener >= 0) { close(listener); unlink(addr.sun_path); }
        if (lights(0, 0, 0)) result = 1;
    }
    if (tcsetattr(fd, TCSANOW, &saved)) { perror("restore"); result = 1; }
    close(fd);
    return result;
}
