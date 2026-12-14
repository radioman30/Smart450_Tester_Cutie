/*
  Tester motor selectare trepte Smart 450 (3227 V009) + senzor poziție Getrag
  Arduino Uno + modul L298N + (opțional) ecran OLED 1,3" cu buton rotativ

  Conexiuni (vezi CABLAJ.md):
    L298N ENA  -> D9  (PWM; scoate jumperul ENA de pe modul)
    L298N IN1  -> D7
    L298N IN2  -> D8
    L298N OUT1/OUT2 -> motor pin 1 / pin 6
    L298N GND  -> GND Arduino (masă comună!)

    Senzor intern motor:  pin 2 (+) -> 5V, pin 4 (-) -> GND
                          pin 5 (A) -> D2, pin 3 (B) -> D3  (+ pull-up 4,7k la 5V)
    Senzor poziție Getrag: pin 1 (+) -> 5V, pin 3 (-) -> GND, pin 2 (semnal) -> A0
    Opțional ACS712 (curent motor) -> A1  (#define CURENT_ACS712 1)
    Ecran OLED + buton rotativ: vezi Ecran.ino (SDA A4, SCL A5, TRA D4, TRB D5, PSH D6, CON D11, BAK D12)

  Comenzi pe serial (115200, "Newline"):
    f / r    rulează înainte / înapoi (se oprește singur după T ms)
    s        stop (frână)
    p150     PWM 0..255   (implicit 120)
    t800     timp maxim rulare ms (50..5000, implicit 600)
    z        zero contor + statistici
    q        raport calitate senzor motor: fronturi A/B, timp în stări (măsurat în us în ISR), factor umplere
    v        flux continuu A0 la 100 Hz (mV) on/off
    w        captură rapidă A0 (64 eșantioane)
    m        monitorizare continuă on/off
    g        mod Serial Plotter on/off
    b        protecție blocaj on/off (OFF doar pt. test motor fără senzor!)
    l        limba RO / EN (salvată în EEPROM)  |  language RO / EN
    ?        ajutor
*/
#include "EcranTipuri.h"
#include <EEPROM.h>

#define CURENT_ACS712 0      // 1 dacă ai pus un ACS712 pe A1
#define ACS712_mV_PER_A 185  // 185 = modul 5A, 100 = 20A, 66 = 30A

const uint8_t PIN_ENA = 9;
const uint8_t PIN_IN1 = 7;
const uint8_t PIN_IN2 = 8;
const uint8_t PIN_A   = 2;   // INT0
const uint8_t PIN_B   = 3;   // INT1
const uint8_t PIN_POZ = A0;
const uint8_t PIN_CUR = A1;

// Protecții
const uint16_t BLOCAJ_MS    = 250;   // fără impulsuri atâta timp => oprire
const uint16_t PORNIRE_MS   = 150;   // grație la pornire
const uint16_t TIMP_MAX_ABS = 5000;

// ---- variabile ISR ----
volatile int32_t  contor = 0;
volatile uint16_t erori  = 0;        // tranziții imposibile (A și B schimbate simultan)
volatile uint8_t  stareVeche = 0;
volatile uint32_t ultimImpuls = 0;
volatile uint32_t fronturiA = 0, fronturiB = 0;
volatile uint32_t stariTimp[4];      // timp [us] petrecut în fiecare stare AB, măsurat în ISR
volatile uint32_t tFront = 0;        // momentul ultimului front

// ---- stare ----
uint8_t  pwm = 120;
uint16_t timpMax = 600;
int8_t   directie = 0;               // 1 înainte, -1 înapoi, 0 oprit
uint32_t tStart = 0;
int32_t  contorStart = 0;
struct Optiuni { uint8_t monitor:1, grafic:1, flux:1, protBlocaj:1; };
Optiuni opt = {0, 0, 0, 1};
uint8_t  limbaEN = 0;              // 0 = RO, 1 = EN
#if CURENT_ACS712
int16_t  acsZero = 512;
#endif

// tabel decodare cuadratură: index = (vechi<<2)|nou ; 2 = tranziție imposibilă
const int8_t QDEC[16] = { 0, +1, -1, 2,  -1, 0, 2, +1,  +1, 2, 0, -1,  2, -1, +1, 0 };

// D2 = A (bit1), D3 = B (bit0) – citire directă din port, rapidă în ISR
static inline uint8_t stareAB() { uint8_t p = PIND; return ((p >> 1) & 2) | ((p >> 3) & 1); }

void isrEncoder() {
  uint8_t nou = stareAB();
  uint32_t acum = micros();
  uint32_t dt = acum - tFront; tFront = acum;
  if (dt < 20000) stariTimp[stareVeche] += dt;   // ignoră opririle (>20 ms între fronturi)
  uint8_t dif = stareVeche ^ nou;
  if (dif & 2) fronturiA++;
  if (dif & 1) fronturiB++;
  int8_t d = QDEC[(stareVeche << 2) | nou];
  if (d == 2) erori++;
  else if (d) { contor += d; ultimImpuls = millis(); }
  stareVeche = nou;
}

int32_t  citContor() { noInterrupts(); int32_t c = contor; interrupts(); return c; }
uint16_t citErori()  { noInterrupts(); uint16_t e = erori; interrupts(); return e; }
uint16_t mvPozitie() { return (uint32_t)analogRead(PIN_POZ) * 5000UL / 1023; }

void zeroStat() {
  noInterrupts(); erori = 0; fronturiA = 0; fronturiB = 0;
  for (uint8_t i = 0; i < 4; i++) stariTimp[i] = 0;
  interrupts();
}

// procent în zecimi (503 = 50,3 %) fără virgulă mobilă și fără 64 biți
uint16_t zecimiProcent(uint32_t parte, uint32_t tot) {
  if (!tot) return 0;
  while (parte > 4000000UL) { parte >>= 1; tot >>= 1; }
  return parte * 1000UL / tot;
}
void printZecimi(uint16_t v) { Serial.print(v / 10); Serial.print('.'); Serial.print(v % 10); }
void printVolti(uint16_t mv) {
  Serial.print(mv / 1000); Serial.print('.');
  uint16_t r = mv % 1000; if (r < 100) Serial.print('0'); if (r < 10) Serial.print('0'); Serial.print(r);
}

void motorStop(const __FlashStringHelper *motiv) {
  analogWrite(PIN_ENA, 255);         // frână: IN1=IN2=LOW cu EN activ
  digitalWrite(PIN_IN1, LOW);
  digitalWrite(PIN_IN2, LOW);
  if (directie) {
    Serial.print(F("# STOP: ")); Serial.print(motiv);
    Serial.print(TX("  durata ", "  duration ")); Serial.print(millis() - tStart);
    Serial.print(TX(" ms, impulsuri ", " ms, pulses ")); Serial.println(citContor() - contorStart);
  }
  directie = 0;
  delay(100);
  analogWrite(PIN_ENA, 0);           // eliberează
}

void motorPornire(int8_t dir) {
  noInterrupts(); contorStart = contor; ultimImpuls = millis(); interrupts();
  directie = dir;
  tStart = millis();
  digitalWrite(PIN_IN1, dir > 0 ? HIGH : LOW);
  digitalWrite(PIN_IN2, dir > 0 ? LOW : HIGH);
  analogWrite(PIN_ENA, pwm);
  Serial.print(TX("# PORNIT ", "# STARTED ")); Serial.print(dir > 0 ? TX("inainte", "forward") : TX("inapoi", "reverse"));
  Serial.print(F(" PWM=")); Serial.print(pwm);
  Serial.print(F(" max ")); Serial.print(timpMax); Serial.println(F(" ms"));
}

int16_t miliAmperi() {
#if CURENT_ACS712
  int16_t s = 0; for (uint8_t i = 0; i < 8; i++) s += analogRead(PIN_CUR);
  int32_t mv = ((int32_t)s - 8L * acsZero) * 5000L / (1023L * 8);
  return mv * 1000L / ACS712_mV_PER_A;
#else
  return INT16_MIN;
#endif
}

void ajutor() {
  Serial.println(TX("# Comenzi: f r s | p<0-255> | t<ms> | z | q | v | w | m | g | b | l | ?", "# Commands: f r s | p<0-255> | t<ms> | z | q | v | w | m | g | b | l | ?"));
  Serial.print(F("# PWM=")); Serial.print(pwm);
  Serial.print(TX("  timp max=", "  max time=")); Serial.print(timpMax); Serial.println(F(" ms"));
  Serial.println(TX("# Coloane: ms dir pwm contor viteza[imp/s] A B erori Vpoz[V] I[mA]", "# Columns: ms dir pwm count speed[pulses/s] A B errors Vpos[V] I[mA]"));
}

void raportCalitate() {
  uint32_t st[4];
  noInterrupts(); uint32_t fa = fronturiA, fb = fronturiB; uint16_t e = erori;
  for (uint8_t i = 0; i < 4; i++) st[i] = stariTimp[i];
  interrupts();
  uint32_t tot = st[0] + st[1] + st[2] + st[3];
  Serial.print(TX("# CALITATE: fronturi A=", "# QUALITY: edges A=")); Serial.print(fa);
  Serial.print(F(" B=")); Serial.print(fb);
  Serial.print(TX(" erori=", " errors=")); Serial.println(e);
  if (!tot) return;
  Serial.print(TX("# timp in stari AB 00/01/11/10 [%]: ", "# time in AB states 00/01/11/10 [%]: "));
  const uint8_t ord[4] = {0, 1, 3, 2};
  for (uint8_t i = 0; i < 4; i++) { printZecimi(zecimiProcent(st[ord[i]], tot)); if (i < 3) Serial.print(F(" / ")); }
  Serial.println();
  Serial.print(TX("# factor umplere A=", "# duty cycle A=")); printZecimi(zecimiProcent(st[2] + st[3], tot));
  Serial.print(F("%  B=")); printZecimi(zecimiProcent(st[1] + st[3], tot));
  Serial.println(TX("%  (ideal ~50%, stari ~25% fiecare)", "%  (ideal ~50%, states ~25% each)"));
}

// captură rapidă A0: 64 eșantioane (~7 ms); buffer pe stivă, nu ocupă RAM permanent
void capturaPozitie() {
  uint16_t buf[64];
  uint32_t t0 = micros();
  for (uint8_t i = 0; i < 64; i++) buf[i] = analogRead(PIN_POZ);
  uint16_t dt = micros() - t0;
  uint16_t mn = 1023, mx = 0; uint32_t sum = 0;
  for (uint8_t i = 0; i < 64; i++) { if (buf[i] < mn) mn = buf[i]; if (buf[i] > mx) mx = buf[i]; sum += buf[i]; }
  Serial.print(TX("# CAPTURA A0: 64 esantioane in ", "# CAPTURE A0: 64 samples in ")); Serial.print(dt); Serial.print(F(" us; min="));
  printVolti(mn * 5000UL / 1023); Serial.print(F("V max=")); printVolti(mx * 5000UL / 1023);
  Serial.print(TX("V medie=", "V mean=")); printVolti(sum * 5000UL / 1023 / 64); Serial.println('V');
  Serial.print(F("# W "));
  for (uint8_t i = 0; i < 64; i++) { Serial.print(buf[i]); Serial.print(' '); }
  Serial.println();
}

// citire comenzi fără clasa String (economie flash + fără fragmentare heap)
void citesteComanda() {
  static char lin[10];
  static uint8_t n = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (n < sizeof(lin) - 1) lin[n++] = ch; continue; }
    if (!n) continue;
    lin[n] = 0; n = 0;
    char c = tolower(lin[0]);
    long v = atol(lin + 1);
    switch (c) {
      case 'f': if (directie) motorStop(TX("comanda noua", "new command")); motorPornire(1); break;
      case 'r': if (directie) motorStop(TX("comanda noua", "new command")); motorPornire(-1); break;
      case 's': motorStop(F("manual")); break;
      case 'p': pwm = constrain(v, 0, 255); if (directie) analogWrite(PIN_ENA, pwm);
                Serial.print(F("# PWM=")); Serial.println(pwm); break;
      case 't': timpMax = constrain(v, 50, TIMP_MAX_ABS);
                Serial.print(TX("# timp max=", "# max time=")); Serial.println(timpMax); break;
      case 'z': noInterrupts(); contor = 0; interrupts(); zeroStat(); Serial.println(F("# zero")); break;
      case 'q': raportCalitate(); break;
      case 'w': capturaPozitie(); break;
      case 'v': opt.flux = !opt.flux; Serial.print(F("# flux A0 100Hz ")); Serial.println(opt.flux ? F("ON") : F("OFF")); break;
      case 'm': opt.monitor = !opt.monitor; Serial.print(F("# monitor ")); Serial.println(opt.monitor ? F("ON") : F("OFF")); break;
      case 'g': opt.grafic = !opt.grafic; break;
      case 'l': limbaEN = !limbaEN; EEPROM.write(0, limbaEN); Serial.println(TX("# limba: romana", "# language: English")); break;
      case 'b': opt.protBlocaj = !opt.protBlocaj; Serial.print(TX("# protectie blocaj ", "# stall protection ")); Serial.println(opt.protBlocaj ? F("ON") : F("OFF")); break;
      default:  ajutor();
    }
  }
}

void afiseaza() {
  static uint32_t tUltim = 0;
  static int32_t cUltim = 0;
  uint16_t perioada = directie ? 50 : 200;
  uint32_t acum = millis();
  if (!(opt.monitor || directie) || acum - tUltim < perioada) return;

  int32_t c = citContor();
  int32_t viteza = (c - cUltim) * 1000L / (int32_t)(acum - tUltim);
  cUltim = c; tUltim = acum;
  uint16_t mv = mvPozitie();
  uint8_t ab = stareAB();

  if (opt.grafic) {   // Serial Plotter
    Serial.print(F("contor:")); Serial.print(c);
    Serial.print(F(" A:")); Serial.print((ab >> 1) * 100);
    Serial.print(F(" B:")); Serial.print((ab & 1) * 100 + 150);
    Serial.print(F(" Vpoz_x100:")); Serial.println(mv / 10);
    return;
  }
  Serial.print(acum); Serial.print('\t');
  Serial.print(directie); Serial.print('\t');
  Serial.print(directie ? pwm : 0); Serial.print('\t');
  Serial.print(c); Serial.print('\t');
  Serial.print(viteza); Serial.print('\t');
  Serial.print(ab >> 1); Serial.print('\t');
  Serial.print(ab & 1); Serial.print('\t');
  Serial.print(citErori()); Serial.print('\t');
  printVolti(mv); Serial.print('\t');
  int16_t ma = miliAmperi();
  if (ma == INT16_MIN) Serial.println('-'); else Serial.println(ma);
}

void verificaProtectii() {
  if (!directie) return;
  uint32_t acum = millis();
  noInterrupts(); uint32_t ui = ultimImpuls; interrupts();
  if (acum - tStart >= timpMax) motorStop(TX("timp expirat", "time elapsed"));
  else if (opt.protBlocaj && acum - tStart > PORNIRE_MS && acum - ui > BLOCAJ_MS)
    motorStop(TX("BLOCAT / fara impulsuri de la senzor (verifica A/B sau motorul)", "STALLED / no pulses from sensor (check A/B or the motor)"));
}

void setup() {
  pinMode(PIN_ENA, OUTPUT); pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  analogWrite(PIN_ENA, 0); digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  pinMode(PIN_A, INPUT_PULLUP);      // plus pull-up extern 4,7k recomandat
  pinMode(PIN_B, INPUT_PULLUP);
  Serial.begin(115200);
  stareVeche = stareAB();
  attachInterrupt(digitalPinToInterrupt(PIN_A), isrEncoder, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_B), isrEncoder, CHANGE);
#if CURENT_ACS712
  int32_t s = 0; for (uint8_t i = 0; i < 64; i++) s += analogRead(PIN_CUR);
  acsZero = s / 64;
#endif
  limbaEN = EEPROM.read(0) == 1;     // 0xFF (EEPROM nou) = română
  ecranSetup();
  Serial.println(TX("# Tester Smart 450 - motor selectare + senzori", "# Smart 450 tester - gear selector motor + sensors"));
  ajutor();
}

void loop() {
  static uint32_t tFlux = 0;
  if (opt.flux && millis() - tFlux >= 10) { tFlux = millis(); Serial.print(F("V ")); Serial.println(mvPozitie()); }
  citesteComanda();
  verificaProtectii();
  afiseaza();
  ecranLoop();
}
