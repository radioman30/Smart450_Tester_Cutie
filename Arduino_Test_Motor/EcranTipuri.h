#pragma once
#include <Arduino.h>
struct Buton { uint8_t pin; bool apasat; uint32_t t; };
enum Ecran : uint8_t { E_MENIU, E_M_MOTOR, E_M_SENZOR, E_MONITOR, E_MANUAL, E_CALITATE, E_PORNIRI, E_POZITIE, E_PINI };
struct Rezultat { int32_t imp; uint32_t fa, fb; uint16_t vmax, err, dA, dB; };   // dA/dB în zecimi de %
