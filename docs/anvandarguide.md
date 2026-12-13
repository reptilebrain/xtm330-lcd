# Användarguide för XTM 330 med OpenWrt

Tryck på **högerpil** för att tända skärmen och gå till nästa sida.
Ett tryck byter sida även om bakgrundsbelysningen var släckt.
Pilarna ändrar inga inställningar på routern.

| Knapp | Funktion |
| --- | --- |
| Höger eller ned | Nästa sida. Efter systemstatus kommer startsidan. |
| Vänster eller upp | Föregående sida. Från startsidan kommer du till systemstatus. |

Med standardinställningarna växlar sidan var tionde sekund. Efter ett
knapptryck stannar tjänsten på den valda sidan i 30 sekunder. Varje nytt
tryck börjar en ny period. Sedan släcks belysningen och sidväxlingen
fortsätter. Texten uppdateras även när belysningen är släckt.

## Vad visar sidorna?

| Sida | Innehåll |
| --- | --- |
| 1. Start | Modell och installerad OpenWrt-version |
| 2. Kylning | Temperaturgivarna temp5 och temp6, varv per minut och PWM1 i procent |
| 3. Nätverk | IPv4-adresser på WAN och LAN. Två streck betyder att tjänsten inte hittade någon adress. |
| 4. System | CPU- och minnesanvändning samt drifttid i dagar och timmar, minuter och sekunder |

Fläktens procenttal är styrsignalens andel av 255. Det anger inte hur
nära fläkten är sitt högsta varvtal. LCD-tjänsten läser bara givarna.
Den ändrar varken fläktkurvan eller nätverksinställningarna.

## Belysning och statusdiod

LCD:n har gulgrön bakgrundsbelysning. Dioden till vänster är separat.
Som standard är dioden släckt. Du kan välja fast grönt sken medan
tjänsten körs. Grönt visar då att tjänsten har tänt dioden och säger
inget om internetanslutningen.

Vi har också fått dioden att blinka rött och grönt i manuella tester.
Den här versionen har inga automatiska larm. Se [testprotokollet](testprotokoll.md)
för skillnaden mellan vad hårdvaran klarar och vad tjänsten använder.

## Ändra inställningar

Kör kommandona på OpenWrt-routern. Läs först av nuvarande värden med
`uci show xtm330-lcd`. Inställningarna finns i `/etc/config/xtm330-lcd`.

| Inställning | Standard | Betydelse |
| --- | --- | --- |
| backlight_timeout | 30 | Sekunder tills belysningen släcks. 0 håller den tänd. |
| rotate_interval | 10 | Sekunder mellan sidbyten. 0 ger enbart manuell navigering. |
| green_led | 0 | 0 släcker dioden, 1 ger fast grönt sken. |
| wan_device | port0 | Linux-enhet för WAN |
| lan_device | br-lan | Linux-enhet för LAN |

Båda tidsvärdena kan vara 0–86400 sekunder. Vid automatisk sidväxling
används det längsta av de två tidsvärdena som paus efter ett knapptryck.

### Exempel för manuell sidväxling och fast grönt sken

```sh
uci set xtm330-lcd.main.rotate_interval='0'
uci set xtm330-lcd.main.green_led='1'
uci commit xtm330-lcd
/etc/init.d/xtm330-lcd restart
```

### Återställ de två värdena till standard

```sh
uci set xtm330-lcd.main.rotate_interval='10'
uci set xtm330-lcd.main.green_led='0'
uci commit xtm330-lcd
/etc/init.d/xtm330-lcd restart
```

## Felsökning

Kontrollera driftstatus, autostart och logg på routern.

```sh
/etc/init.d/xtm330-lcd status
/etc/init.d/xtm330-lcd enabled && echo "Autostart aktiverad"
logread -e xtm330-lcd
```

- **Texten står still.** Kontrollera att rotate_interval är större än 0
  och vänta ut pausen efter senaste knapptryckningen. Senaste texten kan
  ligga kvar även när tjänsten är stoppad.
- **Ingen reaktion på pilarna.** Kontrollera att tjänsten körs och att
  inget annat program använder `/dev/ttyS1`. Stoppa tjänsten före manuella
  serieportstester. Systemkonsolen använder `/dev/ttyS0`.
- **Fel eller saknad IP-adress.** Jämför `ip -4 addr` med wan_device och
  lan_device. Ange Linux-enheternas namn.
- **Temp unavailable eller Fan unavailable.** Kontrollera att givarna
  finns under `/sys/bus/i2c/devices/0-002d/`.

[Installation och bygge](service.md) · [Serieprotokoll](protocol.md) · [Källor](sources.md)
