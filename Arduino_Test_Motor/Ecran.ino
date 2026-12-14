/*
  Ecran OLED 1,3" 128x64 I2C + buton rotativ + BACK / CONFIRM
  OLED 1.3" 128x64 I2C + rotary encoder + BACK / CONFIRM

  Conexiuni / Wiring:
    VCC -> 5V      GND -> GND
    SDA -> A4      SCL -> A5
    TRA -> D4      TRB -> D5      PSH (apăsare buton rotativ / knob push) -> D6
    CON -> D11     BAK -> D12

  Meniu / Menu: Test motor, Test senzor (sensor), Pini (pins), Limba/Language (RO/EN, salvat în EEPROM).
  Rotești = alegi, PSH sau CONFIRM = intri, BACK = înapoi.
  Turn = select, PSH or CONFIRM = enter, BACK = back.
*/
#include <U8g2lib.h>
#include <Wire.h>
#include <EEPROM.h>

#define OLED_SH1106 1   // 1 = SH1106 (tipic la 1,3"), 0 = SSD1306 (dacă imaginea e decalată cu 2 pixeli)
#define KNOB_DIV    4   // tranziții pe un pas (clic) al butonului rotativ; pune 2 dacă sare câte 2
#define EE_LIMBA    0   // adresa EEPROM pentru limbă: 0 = RO, 1 = EN

#if OLED_SH1106
U8G2_SH1106_128X64_NONAME_1_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
#else
U8G2_SSD1306_128X64_NONAME_1_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
#endif

const uint8_t PIN_TRA = 4, PIN_TRB = 5, PIN_PSH = 6, PIN_CON = 11, PIN_BAK = 12;

// ---------- buton rotativ (pin change interrupt pe D4/D5) ----------
volatile int16_t knobRaw = 0;
volatile uint8_t knobVechi = 0;
ISR(PCINT2_vect) {
  uint8_t n = (((PIND >> 4) & 1) << 1) | ((PIND >> 5) & 1);
  int8_t d = QDEC[(knobVechi << 2) | n];
  if (d == 1 || d == -1) knobRaw += d;
  knobVechi = n;
}
int8_t knobPasi() {
  static int16_t ultim = 0;
  noInterrupts(); int16_t r = knobRaw; interrupts();
  int16_t p = r / KNOB_DIV;
  int8_t d = p - ultim; ultim = p;
  return d;
}

// ---------- butoane ----------
Buton bPSH = {PIN_PSH, false, 0}, bCON = {PIN_CON, false, 0}, bBAK = {PIN_BAK, false, 0};
bool apasare(Buton &b) {           // true o singură dată la apăsare
  bool jos = digitalRead(b.pin) == LOW;
  if (jos != b.apasat && millis() - b.t > 40) { b.apasat = jos; b.t = millis(); return jos; }
  return false;
}

// ---------- texte meniu (RO / EN) ----------
const char p0[] PROGMEM = "Test motor";
const char p1[] PROGMEM = "Test senzor";
const char p2[] PROGMEM = "Pini conectori";
const char p3[] PROGMEM = "Limba: Romana";
const char *const M_PRINC_RO[] PROGMEM = {p0, p1, p2, p3};
const char q0[] PROGMEM = "Motor test";
const char q1[] PROGMEM = "Sensor test";
const char q2[] PROGMEM = "Connector pins";
const char q3[] PROGMEM = "Language: English";
const char *const M_PRINC_EN[] PROGMEM = {q0, q1, q2, q3};

const char mm0[] PROGMEM = "Motor manual";
const char mm1[] PROGMEM = "Test calitate";
const char mm2[] PROGMEM = "Test porniri";
const char *const M_MOTOR_RO[] PROGMEM = {mm0, mm1, mm2};
const char me0[] PROGMEM = "Manual drive";
const char me1[] PROGMEM = "Quality test";
const char me2[] PROGMEM = "Start test";
const char *const M_MOTOR_EN[] PROGMEM = {me0, me1, me2};

const char ms0[] PROGMEM = "Senzor motor A/B";
const char ms1[] PROGMEM = "Senzor pozitie";
const char *const M_SENZOR_RO[] PROGMEM = {ms0, ms1};
const char se0[] PROGMEM = "Motor sensor A/B";
const char se1[] PROGMEM = "Position sensor";
const char *const M_SENZOR_EN[] PROGMEM = {se0, se1};

// ---------- stare ecran ----------
Ecran ecran = E_MENIU;
int8_t selPrinc = 0, selMotor = 0, selSenzor = 0;

uint8_t pwmManual = 180;
uint8_t pwmPorniri = 140;

Rezultat rzF, rzR;
bool areCalitate = false;
uint8_t porniriOk = 0, porniriTot = 0, porniriOkF = 0, porniriOkR = 0;
bool arePorniri = false;
uint8_t graf[64]; uint8_t grafPoz = 0;      // 64 puncte, desenate la 2 px

// valori „înghețate” pentru desenare (bucla page-mode desenează de mai multe ori)
int32_t sCont; uint16_t sVit, sErr, sMv; uint8_t sAB;

// ---------- desenare ----------
void titlu(const __FlashStringHelper *t) {   // titlu normal + linie dublă dedesubt (lizibil)
  oled.setFont(u8g2_font_6x10_tr);
  oled.setCursor(0, 8); oled.print(t);
  oled.drawHLine(0, 10, 128);
  oled.drawHLine(0, 11, 128);
}

void desenLista(const __FlashStringHelper *t, const char *const *lista, uint8_t n, int8_t sel) {
  titlu(t);
  int8_t start = sel > 3 ? sel - 3 : 0;
  for (uint8_t i = 0; i < 4 && start + i < n; i++) {
    uint8_t k = start + i, y = 23 + i * 12;
    char buf[20]; strcpy_P(buf, (PGM_P)pgm_read_word(&lista[k]));
    if (k == sel) { oled.drawBox(0, y - 9, 128, 12); oled.setDrawColor(0); }
    oled.setCursor(2, y); oled.print(k == sel ? '>' : ' '); oled.print(buf);
    oled.setDrawColor(1);
  }
}

void printVoltiOled(uint16_t mv, uint8_t zec) {   // zec = 2 sau 3 zecimale
  oled.print(mv / 1000); oled.print('.');
  uint16_t r = mv % 1000;
  if (zec == 2) { r /= 10; if (r < 10) oled.print('0'); }
  else { if (r < 100) oled.print('0'); if (r < 10) oled.print('0'); }
  oled.print(r);
}

void desenMonitor() {
  titlu(TX("SENZOR MOTOR  PSH=0", "MOTOR SENSOR  PSH=0"));
  oled.setCursor(0, 22); oled.print(TX("Contor: ", "Count: ")); oled.print(sCont);
  oled.setCursor(0, 33); oled.print(TX("Viteza: ", "Speed: ")); oled.print(sVit); oled.print(F(" imp/s"));
  oled.setCursor(0, 44); oled.print(F("A=")); oled.print(sAB >> 1); oled.print(F(" B=")); oled.print(sAB & 1);
  oled.print(F("  Err=")); oled.print(sErr);
  oled.setCursor(0, 55); oled.print(TX("Poz: ", "Pos: ")); printVoltiOled(sMv, 2); oled.print('V');
  oled.drawFrame(64, 48, 64, 8); oled.drawBox(64, 48, (uint32_t)sMv * 64 / 5000, 8);
}

const __FlashStringHelper *textDirectie() {
  if (directie > 0) return TX("> INAINTE", "> FORWARD");
  if (directie < 0) return TX("< INAPOI", "< REVERSE");
  return TX("oprit", "stopped");
}

void desenManual() {
  titlu(TX("MOTOR MANUAL", "MANUAL DRIVE"));
  oled.setCursor(0, 22); oled.print(TX("PWM (rotire): ", "PWM (turn): ")); oled.print(pwmManual);
  oled.drawFrame(0, 25, 128, 6); oled.drawBox(0, 25, (uint16_t)pwmManual * 128 / 255, 6);
  oled.setCursor(0, 41); oled.print(textDirectie());
  oled.setCursor(70, 41); oled.print(sVit); oled.print(F(" i/s"));
  oled.setCursor(0, 52); oled.print(TX("Contor ", "Count ")); oled.print(sCont); oled.print(F(" E=")); oled.print(sErr);
  oled.setCursor(0, 63); oled.print(TX("PSH=inai CON=inap", "PSH=fwd CON=rev"));
}

void desenRezLinie(uint8_t y, char lit, const Rezultat &r) {
  oled.setCursor(0, y); oled.print(lit); oled.print(' ');
  oled.print(r.imp < 0 ? -r.imp : r.imp); oled.print(F(" v")); oled.print(r.vmax);
  oled.print(F(" E")); oled.print(r.err);
  oled.print(' '); oled.print((r.dA + 5) / 10); oled.print('/'); oled.print((r.dB + 5) / 10); oled.print('%');
}

bool verdictCalitate() {
  const Rezultat *r[2] = {&rzF, &rzR};
  for (uint8_t i = 0; i < 2; i++) {
    if (r[i]->err > 0) return false;
    if (r[i]->imp < 200 && r[i]->imp > -200) return false;
    int32_t dif = (int32_t)r[i]->fa - (int32_t)r[i]->fb; if (dif < 0) dif = -dif;
    if (dif > 3 + (int32_t)(r[i]->fa / 100)) return false;
    if (r[i]->dA < 400 || r[i]->dA > 600 || r[i]->dB < 400 || r[i]->dB > 600) return false;
  }
  uint16_t a = rzF.vmax, b = rzR.vmax;
  if (a == 0 || b == 0) return false;
  if ((a > b ? a - b : b - a) * 10 > (a > b ? a : b)) return false;   // diferență > 10 %
  return true;
}

const __FlashStringHelper *textVerdict(bool ok) { return ok ? TX("BUN", "GOOD") : TX("VERIFICA", "CHECK"); }

void desenCalitate() {
  titlu(TX("TEST CALITATE", "QUALITY TEST"));
  if (!areCalitate) {
    oled.setCursor(0, 26); oled.print(TX("PWM 255, 3 s fiecare", "PWM 255, 3 s each"));
    oled.setCursor(0, 37); oled.print(TX("sens. Arbore liber!", "way. Shaft free!"));
    oled.setCursor(0, 56); oled.print(F("CONFIRM = start"));
    return;
  }
  desenRezLinie(22, 'F', rzF);
  desenRezLinie(33, 'R', rzR);
  oled.setFont(u8g2_font_9x15B_tr);
  oled.setCursor(0, 51); oled.print(textVerdict(verdictCalitate()));
  oled.setFont(u8g2_font_6x10_tr);
  oled.setCursor(0, 63); oled.print(TX("CON=repeta BACK=iesi", "CON=again BACK=exit"));
}

void desenPorniri() {
  titlu(TX("TEST PORNIRI", "START TEST"));
  oled.setCursor(0, 22); oled.print(TX("PWM (rotire): ", "PWM (turn): ")); oled.print(pwmPorniri);
  oled.setCursor(0, 33); oled.print(TX("10 inainte+10 inapoi", "10 fwd + 10 reverse"));
  if (arePorniri) {
    oled.setCursor(0, 45); oled.print(TX("Reusite: ", "Started: ")); oled.print(porniriOk); oled.print('/'); oled.print(porniriTot);
    oled.setCursor(0, 55); oled.print(F("F ")); oled.print(porniriOkF); oled.print(F("/10  R ")); oled.print(porniriOkR); oled.print(F("/10"));
  } else { oled.setCursor(0, 50); oled.print(TX("300 ms / pornire", "300 ms / start")); }
  oled.setCursor(0, 64); oled.print(F("CONFIRM = start"));
}

void desenPozitie() {
  titlu(TX("SENZOR POZITIE (A0)", "POSITION SENSOR (A0)"));
  oled.setFont(u8g2_font_9x15B_tr);
  oled.setCursor(0, 27); printVoltiOled(sMv, 3); oled.print(F(" V"));
  oled.setFont(u8g2_font_6x10_tr);
  // unghi relativ 0..100 % pe plaja 0,11..4,88 V
  int16_t pr = ((int32_t)sMv - 110) * 100 / (4880 - 110); pr = constrain(pr, 0, 100);
  oled.setCursor(92, 27); oled.print(pr); oled.print('%');
  for (uint8_t x = 0; x < 63; x++) {
    uint8_t a = graf[(grafPoz + x) & 63], b = graf[(grafPoz + x + 1) & 63];
    if ((a > b ? a - b : b - a) < 12) oled.drawLine(x * 2, 63 - a, x * 2 + 2, 63 - b);
    else oled.drawPixel(x * 2, 63 - a);
  }
}

void desenPini() {
  titlu(TX("PINI CONECTORI", "CONNECTOR PINS"));
  oled.setCursor(0, 22); oled.print(F("Motor: 1,6=motor"));
  oled.setCursor(0, 32); oled.print(F(" 2=+5V 4=GND"));
  oled.setCursor(0, 42); oled.print(F(" 5=A>D2  3=B>D3"));
  oled.setCursor(0, 53); oled.print(F("Getrag: 1=+ 3=GND"));
  oled.setCursor(0, 63); oled.print(TX(" 2=semnal > A0", " 2=signal > A0"));
}

void deseneaza() {
  oled.firstPage();
  do {
    oled.setFont(u8g2_font_6x10_tr);
    switch (ecran) {
      case E_MENIU:    desenLista(F("TESTER SMART 450"), limbaEN ? M_PRINC_EN : M_PRINC_RO, 4, selPrinc); break;
      case E_M_MOTOR:  desenLista(TX("TEST MOTOR", "MOTOR TEST"), limbaEN ? M_MOTOR_EN : M_MOTOR_RO, 3, selMotor); break;
      case E_M_SENZOR: desenLista(TX("TEST SENZOR", "SENSOR TEST"), limbaEN ? M_SENZOR_EN : M_SENZOR_RO, 2, selSenzor); break;
      case E_MONITOR:  desenMonitor(); break;
      case E_MANUAL:   desenManual(); break;
      case E_CALITATE: desenCalitate(); break;
      case E_PORNIRI:  desenPorniri(); break;
      case E_POZITIE:  desenPozitie(); break;
      case E_PINI:     desenPini(); break;
    }
  } while (oled.nextPage());
}

void desenProgres(const __FlashStringHelper *t, uint8_t pas, uint8_t total) {
  oled.firstPage();
  do {
    titlu(t);
    oled.setCursor(0, 24); oled.print(directie ? textDirectie() : TX("pauza", "pause"));
    oled.setCursor(80, 24); oled.print(pas); oled.print('/'); oled.print(total);
    oled.setCursor(0, 38); oled.print(TX("Viteza ", "Speed ")); oled.print(sVit); oled.print(F(" imp/s"));
    oled.setCursor(0, 50); oled.print(TX("Contor ", "Count ")); oled.print(sCont); oled.print(F(" E=")); oled.print(sErr);
    oled.setCursor(0, 62); oled.print(TX("BACK = oprire", "BACK = stop"));
  } while (oled.nextPage());
}

// actualizează sVit/sCont/sErr
void masoara() {
  static uint32_t tU = 0; static int32_t cU = 0;
  uint32_t acum = millis();
  int32_t c = citContor();
  if (acum - tU >= 100) {
    int32_t d = c - cU; if (d < 0) d = -d;
    sVit = d * 1000UL / (acum - tU); cU = c; tU = acum;
  }
  sCont = c;
  sErr = citErori();
  sAB = stareAB();
  sMv = mvPozitie();
}

// rulare blocantă cu ecran de progres; întoarce false dacă s-a apăsat BACK
bool ruleaza(int8_t dir, uint8_t p, uint16_t ms, Rezultat *r, const __FlashStringHelper *t, uint8_t pas, uint8_t total) {
  uint8_t pwmV = pwm; uint16_t tmV = timpMax;
  pwm = p; timpMax = ms;
  if (r) zeroStat();
  int32_t c0 = citContor();
  uint16_t vmax = 0; uint32_t tD = 0;
  bool anulat = false;
  motorPornire(dir);
  while (directie) {
    verificaProtectii();
    masoara();
    if (directie && sVit > vmax && millis() - tStart > 150) vmax = sVit;
    if (apasare(bBAK)) { motorStop(F("BACK")); anulat = true; }
    if (millis() - tD > 120) { tD = millis(); desenProgres(t, pas, total); }
  }
  delay(250);
  if (r) {
    r->imp = citContor() - c0; r->vmax = vmax;
    noInterrupts(); r->fa = fronturiA; r->fb = fronturiB; r->err = erori; interrupts();
    uint32_t st[4];
    noInterrupts(); for (uint8_t i = 0; i < 4; i++) st[i] = stariTimp[i]; interrupts();
    uint32_t tot = st[0] + st[1] + st[2] + st[3];
    r->dA = zecimiProcent(st[2] + st[3], tot);
    r->dB = zecimiProcent(st[1] + st[3], tot);
  }
  pwm = pwmV; timpMax = tmV;
  return !anulat;
}

void testCalitate() {
  areCalitate = false;
  if (!ruleaza(1, 255, 3000, &rzF, TX("CALITATE inainte", "QUALITY forward"), 1, 2)) return;
  delay(500);
  if (!ruleaza(-1, 255, 3000, &rzR, TX("CALITATE inapoi", "QUALITY reverse"), 2, 2)) return;
  areCalitate = true;
  Serial.print(TX("# ECRAN test calitate: ", "# SCREEN quality test: ")); Serial.println(textVerdict(verdictCalitate()));
}

void testPorniri() {
  arePorniri = false; porniriOk = porniriOkF = porniriOkR = 0; porniriTot = 0;
  for (uint8_t i = 0; i < 20; i++) {
    int8_t dir = i < 10 ? 1 : -1;
    int32_t c0 = citContor();
    if (!ruleaza(dir, pwmPorniri, 300, NULL, TX("TEST PORNIRI", "START TEST"), i + 1, 20)) return;
    int32_t d = citContor() - c0; if (d < 0) d = -d;
    porniriTot++;
    if (d >= 5) { porniriOk++; if (dir > 0) porniriOkF++; else porniriOkR++; }
    delay(300);
  }
  arePorniri = true;
  Serial.print(TX("# ECRAN porniri PWM ", "# SCREEN starts PWM ")); Serial.print(pwmPorniri); Serial.print(F(": "));
  Serial.print(porniriOk); Serial.println(F("/20"));
}

void setLimba(uint8_t en) {
  limbaEN = en ? 1 : 0;
  if (EEPROM.read(EE_LIMBA) != limbaEN) EEPROM.write(EE_LIMBA, limbaEN);
}

// ---------- API apelat din programul principal ----------
void ecranSetup() {
  pinMode(PIN_TRA, INPUT_PULLUP); pinMode(PIN_TRB, INPUT_PULLUP);
  pinMode(PIN_PSH, INPUT_PULLUP); pinMode(PIN_CON, INPUT_PULLUP); pinMode(PIN_BAK, INPUT_PULLUP);
  knobVechi = (digitalRead(PIN_TRA) << 1) | digitalRead(PIN_TRB);
  PCMSK2 |= _BV(PCINT20) | _BV(PCINT21);   // D4, D5
  PCICR  |= _BV(PCIE2);
  oled.setBusClock(400000);
  oled.begin();
}

void ecranLoop() {
  static uint32_t tDesen = 0, tGraf = 0;
  int8_t k = knobPasi();
  bool psh = apasare(bPSH), con = apasare(bCON), bak = apasare(bBAK);
  bool intra = psh || con;

  switch (ecran) {
    case E_MENIU:
      if (k) selPrinc = constrain(selPrinc + k, 0, 3);
      if (intra) {
        if (selPrinc == 3) setLimba(!limbaEN);       // comută RO <-> EN pe loc
        else ecran = selPrinc == 0 ? E_M_MOTOR : selPrinc == 1 ? E_M_SENZOR : E_PINI;
      }
      break;
    case E_M_MOTOR:
      if (k) selMotor = constrain(selMotor + k, 0, 2);
      if (intra) ecran = selMotor == 0 ? E_MANUAL : selMotor == 1 ? E_CALITATE : E_PORNIRI;
      if (bak) ecran = E_MENIU;
      break;
    case E_M_SENZOR:
      if (k) selSenzor = constrain(selSenzor + k, 0, 1);
      if (intra) ecran = selSenzor == 0 ? E_MONITOR : E_POZITIE;
      if (bak) ecran = E_MENIU;
      break;
    case E_MONITOR:
      if (psh) { noInterrupts(); contor = 0; erori = 0; interrupts(); }
      if (bak) ecran = E_M_SENZOR;
      break;
    case E_MANUAL:
      if (k) { int v = pwmManual + k * 5; pwmManual = constrain(v, 0, 255); if (directie) analogWrite(PIN_ENA, pwmManual); }
      if (psh || con) {
        if (directie) motorStop(F("ecran/screen"));
        else { pwm = pwmManual; motorPornire(psh ? 1 : -1); }
      }
      if (bak) { if (directie) motorStop(F("ecran/screen")); ecran = E_M_MOTOR; }
      break;
    case E_CALITATE:
      if (con || psh) testCalitate();
      if (bak) ecran = E_M_MOTOR;
      break;
    case E_PORNIRI:
      if (k) { int v = pwmPorniri + k * 5; pwmPorniri = constrain(v, 60, 255); arePorniri = false; }
      if (con || psh) testPorniri();
      if (bak) ecran = E_M_MOTOR;
      break;
    case E_POZITIE:
      if (bak) ecran = E_M_SENZOR;
      break;
    case E_PINI:
      if (bak || intra) ecran = E_MENIU;
      break;
  }

  masoara();
  if (ecran == E_POZITIE && millis() - tGraf >= 80) {
    tGraf = millis();
    graf[grafPoz] = (uint32_t)sMv * 32 / 5000;   // 0..32 px, sub cifre
    grafPoz = (grafPoz + 1) & 63;
  }
  if (millis() - tDesen >= 80) { tDesen = millis(); deseneaza(); }
}
