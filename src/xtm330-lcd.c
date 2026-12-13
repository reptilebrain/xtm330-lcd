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
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define SENSOR "/sys/bus/i2c/devices/0-002d/"
#define WIDTH 20
#define PAGES 4

static int fd, verbose, page, light = 1, led, timeout = 30, interval = 10;
static const char *wan = "port0", *lan = "br-lan";
static volatile sig_atomic_t stopping;
static int64_t dark_at, rotate_at, refresh_at;
static unsigned char rx[128];
static size_t used;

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

static void key(unsigned char k)
{
    if (k != 1 && k != 2 && k != 4 && k != 8) return;
    page = (page + ((k == 1 || k == 4) ? PAGES - 1 : 1)) % PAGES;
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
            key(rx[2]);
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

static int lights(int color, int on)
{
    unsigned char data[] = {color, 0, on};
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

static void render(char a[80], char b[80])
{
    static char cpu[8] = "--", ram[8] = "--";
    sample(cpu, ram);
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

static int run(void)
{
    char old[2][WIDTH] = {{0}};
    int previous = -1;
    dark_at = now() + timeout * 1000;
    rotate_at = now() + interval * 1000;
    while (!stopping) {
        int64_t t = now();
        if (interval && t >= rotate_at) {
            page = (page + 1) % PAGES;
            rotate_at = t + interval * 1000;
            refresh_at = 0;
        }
        if (timeout && t >= dark_at) light = 0;
        if (light != previous) {
            int wanted = light;
            if (lights(led, wanted)) return 1;
            previous = wanted;
        }
        if (t >= refresh_at) {
            refresh_at = t + 2000;
            char rows[2][80];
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
        if (!stopping && receive(200, -1, NULL, 0) < 0) return 1;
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
    const char *device = "/dev/ttyS1";
    int opt;
    while ((opt = getopt(argc, argv, "d:t:r:w:l:g:v")) != -1) {
        switch (opt) {
        case 'd': device = optarg; break;
        case 't': timeout = seconds(optarg, 86400); break;
        case 'r': interval = seconds(optarg, 86400); break;
        case 'w': wan = optarg; break;
        case 'l': lan = optarg; break;
        case 'g': led = seconds(optarg, 1); break;
        case 'v': verbose = 1; break;
        default: return 2;
        }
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
        result = run();
        if (lights(0, 0)) result = 1;
    }
    if (tcsetattr(fd, TCSANOW, &saved)) { perror("restore"); result = 1; }
    close(fd);
    return result;
}
