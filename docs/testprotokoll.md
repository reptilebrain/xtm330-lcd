# Testprotokoll för XTM 330 – 13 december 2026

## Resultat

LCD:n har gulgrön bakgrundsbelysning. **Färgvalet gäller dioden till
vänster om displayen.** De två ljuskällorna kan styras oberoende med
samma kommando. Börja med [protokollet](protocol.md) för exakta paket.

| Testmiljö | Avläst på exemplaret |
| --- | --- |
| Modell | WatchGuard XTM 330 (NC5AE7), monterad i rack |
| System | OpenWrt 25.12.5 r33051-f5dae5ece4, Linux 6.12.94, mpc85xx/p2020 |
| U-Boot | 2011.03, WatchGuard 334788, 20 januari 2012 |
| Reservversion | 2011.03, 7 juni 2011, avläst ur reservpartitionen |
| Panelens versionssvar | Lanner_09A_080717- följt av två mellanslag |
| Anslutning | SSH via segfault, därefter lokal serieport på routern |

Isabel gav tipset om ttyS1 vid 19200 baud. Vi kunde göra hela
undersökningen utan att öppna chassit eller starta om routern.
Inga panelinställningar sparades permanent. Vi återställde serieportens
inställningar efter testerna. LCD-texten ändrades tillfälligt under drift.

## Försöken i ordning

1. **Knappar.** Upp, ned, vänster och höger gav fyra tryck och fyra
   släpp. Alla 40 mottagna byte fördelades på åtta giltiga paket.
   Inga byte skickades till panelen under detta test.
2. **Text.** Displayen visade först WatchGuard. När vi skickade 20 byte
   per rad bekräftade panelen båda raderna och vi såg den nya texten.
   De kortare försöken på första raden gav andra svar.
3. **Första belysningsförsöket.** Kommando 0x0E med värdet 100 gav
   varken svar eller synlig ändring. Ping fungerade direkt efteråt.
   Statusfrågan 0x1E och tomma förfrågningar med 0x0D och 0x0E gav inga
   svar. Vi skickade aldrig ett nytt kontrastvärde.
4. **Rätt kommando.** Källkoden för XTM 330 pekade på 0x20. När vi
   provade färgerna var för sig lyste LCD:n gulgrönt i alla tre fallen.
   Dioden var släckt i standardläget och blinkade grönt respektive rött i
   de andra lägena. Den fortsatte blinka när vi enbart släckte LCD:n.
   När vi även satte färgvalet till 0 slocknade dioden.
5. **Blinkning.** Vid grön diod gav 25 snabbare blinkningar än 100.
   Med värdet 0 och släckt LCD lyste dioden med fast grönt sken.
6. **Ljusstyrka.** Vi växlade mellan 1, 50, 100 och 1 i fem sekunder
   per steg utan mörker mellan stegen. Ingen synlig skillnad. Vi avslutade
   med 0. Använd 0 och 1 i programvara. Ingen ljusmätare användes.

## Vad som återstår

- **Kontrast.** OpenWrt visade inga separata LCD- eller
  bakgrundsbelysningsreglage. Vi hittade inget dedikerat kontrastkommando
  i XTM-koden. Eventuell fysisk justering är obekräftad.
- **Diod.** Fast rött är en rimlig hypotes men har inte provats.
  Blinkperiod och pulsförhållande har inte uppmätts. Värdet 100 ska
  därför inte beskrivas som 100 ms.
- **LCD.** Vi har inte testat alla möjliga värden, nationella tecken,
  automatisk knappupprepning eller vad som händer vid omstart.

## Första provkörningen av tjänsten

PowerPC-programmet kördes tillfälligt från /tmp. Panelen kvitterade samtliga
fyra sidor och återgången till startsidan. Givarna visade 45 °C, fläkten
1 826 RPM och PWM 33 %. UCI läste konfigurationen och programmet avslutades
normalt med SIGTERM.

## Permanent installation och knapptest

Vi installerade samma PowerPC-program permanent på XTM 330 och kontrollerade
att programmets, startskriptets och UCI-filens SHA-256-summor stämde med
byggfilerna. Tjänsten startade via procd och panelen fortsatte att svara.
På den fysiska enheten bekräftade användaren att alla fyra pilknappar
fungerade i tjänsten. Höger och ned går till nästa sida, vänster och upp
till föregående sida.

Autostart är aktiverad. Vi kontrollerade startlänken men startade inte
om routern för att prova uppstarten.

## Separat spår från samma undersökning

Fläktstyrningen hör till systerprojektet xtm330-fan-control. W83793 på
`/sys/bus/i2c/devices/0-002d` visade 46 °C på temp5 och temp6, PWM1 84,
fan1 1829 RPM och PWM2 samt PWM3 192 vid en avläsning. Övriga varvtal
var 0. Värdena är en ögonblicksbild. Kopplingen mellan PWM3 och den
oanvända FAN2-kontakten är fortfarande obekräftad. Vi ändrade inga
fläktinställningar.
