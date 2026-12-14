#pragma once
#include <Arduino.h>
struct Buton { uint8_t pin; bool apasat; uint32_t t; };
enum Ecran : uint8_t { E_MENIU, E_M_MOTOR, E_M_SENZOR, E_MONITOR, E_MANUAL, E_CALITATE, E_PORNIRI, E_POZITIE, E_PINI };
struct Rezultat { int32_t imp; uint32_t fa, fb; uint16_t vmax, err, dA, dB; };   // dA/dB în zecimi de %

// limbă interfață: 0 = română, 1 = engleză (salvată în EEPROM, comutată din meniu sau cu comanda serial 'l')
extern uint8_t limbaEN;
#define TX(ro, en) (limbaEN ? F(en) : F(ro))
