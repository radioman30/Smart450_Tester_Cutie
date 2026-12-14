# Tester Arduino Uno + L298N – motor selectare Smart 450 + senzori

## Schemă

```
 Sursă 12 V (ideal cu limitare 3 A; altfel siguranță 5 A)
   (+) ──────────────── L298N  +12V
   (–) ──────────────── L298N  GND ─────────── GND Arduino   (MASĂ COMUNĂ!)

 L298N OUT1 ─────────── motor pin 1
 L298N OUT2 ─────────── motor pin 6
 L298N ENA  ─────────── D9   (scoate jumperul de pe ENA)
 L298N IN1  ─────────── D7
 L298N IN2  ─────────── D8
 L298N jumper 5V-EN: lasă-l (regulatorul modulului e OK la 12 V), dar NU lega 5V-ul modulului la Arduino

 Arduino 5V ──┬──────── motor pin 2  (senzor +)
              ├──────── senzor poziție pin 1 (+)
              ├─[4k7]── D2
              └─[4k7]── D3
 Arduino GND ─┬──────── motor pin 4  (senzor –)
              └──────── senzor poziție pin 3 (–)
 motor pin 5 (A) ────── D2
 motor pin 3 (B) ────── D3
 senzor poziție pin 2 ─ A0

 Opțional: ACS712 în serie pe firul OUT1 → motor, ieșire → A1  (în .ino: CURENT_ACS712 1)
```

## Limitele L298N – important
- L298N suportă ~2 A continuu / ~3 A vârf pe canal și pierde 2–3 V pe tranzistoare.
  Motorul trage ~2–4 A în gol și mult mai mult blocat → **numai rulări scurte** (programul oprește singur
  după `t` ms, implicit 600 ms, și la blocaj).
- Pornește cu PWM mic (`p100`–`p150`) și crește treptat.
- Dacă L298N se încinge sau motorul abia se învârte: leagă cele 2 canale în paralel
  (OUT1+OUT3, OUT2+OUT4, IN1+IN3, IN2+IN4, ENA+ENB) sau folosește un BTS7960 (43 A) – același program merge,
  doar R_EN/L_EN = HIGH, RPWM/LPWM pe pinii IN.
- Nu lăsa motorul blocat în capăt de cursă: arborele trebuie să fie liber pe masă.

## Utilizare
1. Încarcă `Arduino_Test_Motor.ino` (placa Arduino Uno). Serial Monitor 115200, „Newline”.
2. **Întâi senzorii, fără 12 V:** `m` → rotește arborele motorului încet cu mâna.
   - `contor` trebuie să crească într-un sens și să scadă în celălalt; A și B alternează 0/1.
   - `erori` trebuie să rămână ~0 (erorile = A și B schimbate simultan → contact prost/senzor defect).
   - Rotește senzorul de poziție: `Vpoz` trebuie să varieze lin.
3. **Apoi motorul:** `p120`, `f`, `r`. Urmărește `viteza` – similară în ambele sensuri, fără căderi la 0.
4. `g` = mod grafic pentru Serial Plotter (A, B, contor, Vpoz).
5. Dacă motorul se oprește cu „BLOCAT / fara impulsuri”: fie senzorul A/B nu dă semnal, fie motorul nu se învârte.
   Pentru a testa doar motorul: `b` (dezactivează protecția), dar ține `t` mic.

## Coloane afișate
`ms  dir  pwm  contor  viteza[imp/s]  A  B  erori  Vpoz[V]  I[A]`

## Interpretare
| Observație | Cauză probabilă |
|---|---|
| contor nu se schimbă, A/B fixe | senzor intern mort, alimentare greșită, pini inversați |
| doar A sau doar B comută | un canal mort → calculatorul cutiei dă eroare |
| `erori` cresc mult | contacte oxidate, semnal zgomotos, magnet fisurat |
| viteza variază mult / se oprește în anumite poziții | perii uzate / colector |
| viteza mult diferită între sensuri | mecanică grea, perii decalate |
| Vpoz sare sau cade la 0 în timpul rotirii | pistă/senzor poziție uzat |

Pinout: vezi `..\TESTARE_COMPONENTE.md` (sursă: evilution.co.uk / fq101.co.uk, neoficial; tensiunea de 5 V e presupusă).

## Ecran OLED 1,3" + buton rotativ (modulul cu BACK / CONFIRM)

| Pin modul | Arduino Uno |
|---|---|
| VCC | 5V |
| GND | GND |
| SDA | A4 |
| SCL | A5 |
| TRA | D4 |
| TRB | D5 |
| PSH (apăsare buton rotativ) | D6 |
| CON (CONFIRM) | D11 |
| BAK (BACK) | D12 |

Meniu (rotești = alegi, PSH/CONFIRM = intri, BACK = înapoi):
- **Test motor**
  - *Motor manual* – rotire = PWM (pas 5), PSH = înainte, CONFIRM = înapoi (oprire singur după 600 ms; apăsare în timpul rulării = stop)
  - *Test calitate* – CONFIRM: 3 s înainte + 3 s înapoi la PWM 255 → impulsuri, viteză max, erori, umplere A/B, verdict BUN / VERIFICA
  - *Test porniri* – rotire = PWM (implicit 140), CONFIRM: 10 porniri înainte + 10 înapoi a câte 300 ms → reușite x/20
- **Test senzor**
  - *Senzor motor A/B* – contor, viteză, A/B, erori, tensiune senzor poziție (rotești cu mâna; PSH = zero)
  - *Senzor pozitie* – tensiune mare, procent din tură, grafic în timp real
- **Pini conectori** – pinii motorului și ai senzorului Getrag
- **Limba: Romana / Language: English** – PSH/CONFIRM comută limba pe loc; se păstrează în EEPROM (și comanda serial `l`)

Dacă imaginea e decalată / are o coloană de gunoi pe margine: în `Ecran.ino` pune `#define OLED_SH1106 0` (SSD1306).
Dacă butonul rotativ sare câte 2 pași sau trebuie rotit de 2 ori: schimbă `KNOB_DIV` (4 ↔ 2).
Comenzile pe serial funcționează în continuare.
