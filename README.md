# Tester Smart fortwo 450 – motor selectare trepte + senzor poziție Getrag

Banc de test pentru componentele cutiei de viteze Smart fortwo 450 (2002):
- **motor selectare trepte** `smart 3227 V009` (Q0003227V009000000) cu senzor intern A/B (encoder în cuadratură);
- **senzor poziție treaptă Getrag** (rotativ 360°, ieșire analogică 0,1–4,9 V pe tură).

Hardware: Arduino Uno + driver L298N + sursă 12 V + (opțional) ecran OLED 1,3" SH1106 cu buton rotativ, BACK și CONFIRM.

## Conținut
| Fișier | Ce e |
|---|---|
| `Arduino_Test_Motor/Arduino_Test_Motor.ino` | program principal: comandă motor, decodare A/B în ISR, protecții, comenzi pe serial |
| `Arduino_Test_Motor/Ecran.ino`, `EcranTipuri.h` | meniu pe OLED: Test motor (manual / calitate / porniri), Test senzor (A/B / poziție), Pini |
| `Arduino_Test_Motor/CABLAJ.md` | conexiuni, utilizare, interpretarea rezultatelor |
| `Arduino_Test_Motor/schema_breadboard.png` / `.svg` | schemă de cablaj stil breadboard (cu ecran) |
| `TESTARE_COMPONENTE.md` | pinout conectori + metode de măsurare cu multimetrul |
| `Fisa_test_Smart450_cutie.pdf` | fișa de test printabilă (rezultatele pieselor testate) |
| `Raport_test_motor_3227V009.pdf` | raportul inițial al motorului |
| `Senzor_pozitie_grafic.png` | semnalul senzorului de poziție la rotire manuală |

## Compilare
Placa: Arduino Uno. Bibliotecă: **U8g2**. Ex.: `arduino-cli compile -b arduino:avr:uno Arduino_Test_Motor`

## Comenzi serial (115200, Newline)
`f`/`r` înainte/înapoi · `s` stop · `p<0-255>` PWM · `t<ms>` timp rulare · `z` zero · `q` raport calitate A/B ·
`v` flux A0 100 Hz · `w` captură A0 · `m` monitor · `g` Serial Plotter · `b` protecție blocaj · `?` ajutor

> Pinout-ul conectorilor provine din surse neoficiale (evilution.co.uk, fq101.co.uk); verifică cu multimetrul.
