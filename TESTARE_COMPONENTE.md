# Smart fortwo 450 (2002) – testare componente cutie de viteze

Pozele din acest folder: motor selectare trepte + senzor poziție treaptă (Getrag).

## Identificare piese

| Piesă | Marcaj | Cod |
|---|---|---|
| Motor selectare trepte (Schaltaktuator) | eticheta „smart 3227 V009”, 4310023800 280 03 2 | Q0003227V009000000 (contează „000 3227 V”, sufixul după V nu e decisiv) |
| Senzor poziție treaptă | capac „GETRAG / MCC 000 32xx / MADE IN UK / PA66 GF30” | conector 3 pini |

> Sursele de mai jos sunt site-uri de pasionați (nu documentație oficială Smart). Ele NU precizează
> tipul senzorilor, tensiunea sau rezistențele. 5 V și „Hall” sunt deducții, de aceea se lucrează
> cu sursă cu limitare de curent.

---

## 1. Motor selectare trepte – conector 6 pini

2 pini motor + 4 pini senzor intern de rotație cu 2 canale (A/B).

| Pin | Fir | Pin calculator (Plug 2) | Funcție |
|---|---|---|---|
| 1 | verde | 3 | **Motor** |
| 2 | verde | 33 | Senzor **+** (alimentare) |
| 3 | galben | 14 | Senzor ieșire **B** |
| 4 | alb | 51 | Senzor **–** (masă) |
| 5 | galben | 15 | Senzor ieșire **A** |
| 6 | albastru | 1 | **Motor** |

```
   Sursă 5 V, limită 20–30 mA
   (+) ─────────────── pin 2
   (–) ─────────────── pin 4
                       pin 5 (A) ──┬── multimetru / osciloscop
                                   └── 4,7k la +5 V (pull-up)
                       pin 3 (B) ──┬── multimetru / osciloscop
                                   └── 4,7k la +5 V (pull-up)

   Motor: pin 1 + pin 6 → 12 V cu bec 21 W în serie, 1–2 s, apoi inversat polaritatea
```

### Măsurători motor
- Rezistență pin 1–6 (bobinaj): ~0,3–3 Ω.
- Fiecare pin față de carcasă: infinit (altfel a intrat apă).
- Rotește arborele încet cu mâna și urmărește rezistența 1–6: trebuie să rămână mică și stabilă.
  Sărituri la OL / zeci de Ω = perii uzate sau colector oxidat (defect clasic → blocare în treaptă / eroare schimbare).
- Probă tensiune: 12 V cu limitare 3–5 A sau bec 21 W în serie, 1–2 s pe fiecare polaritate.
  Trebuie să se rotească lin în ambele sensuri, ~2–4 A în gol. Repetă din mai multe poziții (caută „puncte moarte”).

### Măsurători senzor intern (pini 2,3,4,5)
- 5 V pe pin 2 (+) și pin 4 (–), cu limită de curent.
- Rezistențe pull-up 4,7k pe A și B (ieșirile Hall sunt de obicei colector deschis).
- Rotește foarte încet arborele: A și B comută 0 V ↔ ~5 V; pe osciloscop – două dreptunghiuri decalate.
- Un canal care nu comută / stă fix pe 0 sau 5 V = senzor intern defect sau contact oxidat.
- **Nu pune niciodată 12 V pe pinii de senzor.**

---

## 2. Senzor poziție treaptă (Getrag) – conector 3 pini

| Pin | Fir | Pin calculator (Plug 2) | Funcție |
|---|---|---|---|
| 1 | albastru | 79 | **+** alimentare |
| 2 | galben | 19 | **Ieșire semnal** |
| 3 | alb | 60 | **–** masă |

```
   +5 V (limită 20–30 mA) ── pin 1
   GND ───────────────────── pin 3
   pin 2 ── voltmetru / osciloscop (față de pin 3)
```

- Întâi, fără alimentare: măsoară rezistența între pini rotind axul.
  - Potențiometru: o pereche fixă de câțiva kΩ, a treia valoare variază lin.
  - Hall: valorile nu se schimbă la rotire și diferă după polaritatea sondelor.
- Alimentat: rotește încet cuplajul canelat pe toată cursa; tensiunea pe pin 2 trebuie să varieze
  **lin, fără salturi sau căderi**. Dacă variază în trepte, poate fi semnal pe poziții – notează.
- Dacă iese 0 V fix sau egal cu alimentarea: încearcă pull-up 10k de la pin 2 la +5 V. Dacă tot nu se schimbă → defect.

---

## Numerotarea pinilor
- Numerele 1–6 / 1–3 sunt numerotarea Smart a conectorului; caută cifrele turnate mic pe carcasa conectorului (cu lupa).
- Dacă nu se văd: la motor, perechea cu câțiva ohmi = bobinaj (pinii 1 și 6); restul de 4 sunt senzorul.

## Alte componente pe același calculator (pentru referință)

Actuator ambreiaj (6 pini):

| Pin | Fir | Pin calculator | Funcție |
|---|---|---|---|
| 1 | verde | 43 | Senzor – (masă) |
| 2 | galben | 24 | Senzor ieșire B |
| 3 | galben | 4 | Motor |
| 4 | galben | 23 | Senzor ieșire A |
| 5 | albastru | 75 | Senzor + |
| 6 | galben | 5 | Motor |

Senzor turație cutie (2 pini): pin 1 roșu → calc. 11 (+), pin 2 alb → calc. 30 (ieșire).

## Verificare cablaj în mașină
- Eroarea „3 bare” din bord vine des din cablajul spre actuatoare/senzori cutie.
- Continuitate + rezistență de la fiecare pin al conectorului piesei până la pinul calculatorului (tabelele de mai sus).
  Coroziunea poate „bipui” dar avea rezistență mare – notează valorile.
- Test la sarcină: bec 12 V/21 W în serie cu firul; dacă becul e slab, firul e corodat (apa intră prin izolație crăpată).

## În mașină
Cu tester de diagnoză pentru Smart 450 (Star Diagnosis, unele Launch/Autel): citește valorile
senzorului de poziție și fă **procedura de învățare** – obligatorie după schimbarea motorului,
senzorului sau actuatorului de ambreiaj.

## Surse
- https://evilution.co.uk/mod/450-fortwo-transmission-pin-out.htm
- https://fq101.co.uk/how-to-guides/fortwo-450/electrical/540-engine-wiring-harness
- https://evilution.co.uk/mod/450-ecu-pin-out.htm
- https://smartprofi.com/smart-450-schaltaktuator-q0003227v009000000/
