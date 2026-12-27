// Calibración de dos puntos del sensor de suelo. Sin dependencias de Arduino (se prueba en la PC).
#pragma once
#include <math.h>

// Diferencia mínima entre seco y mojado para aceptar una calibración nueva.
// Menos que esto suele ser un cable suelto o el sensor fuera de la tierra.
constexpr float SOIL_CAL_MIN_SPAN_MV = 200.0f;

struct SoilCal {
  float dryMv = NAN;  // lectura con tierra seca  -> 0 %
  float wetMv = NAN;  // lectura recién regada    -> 100 %
  bool valid() const { return !isnan(dryMv) && !isnan(wetMv) && fabsf(wetMv - dryMv) > 1.0f; }
};

// Convierte milivoltios a % de humedad con la calibración. Funciona tanto si el sensor
// baja con la humedad (resistivo y capacitivo típicos) como si sube.
// NAN si no hay calibración válida o la lectura es NAN.
inline float soilPercent(const SoilCal &cal, float mv) {
  if (!cal.valid() || isnan(mv)) return NAN;
  float pct = (mv - cal.dryMv) / (cal.wetMv - cal.dryMv) * 100.0f;
  if (pct < 0.0f) return 0.0f;
  if (pct > 100.0f) return 100.0f;
  return pct;
}

// true si los dos puntos están lo bastante separados como para guardarlos.
inline bool soilCalAcceptable(float dryMv, float wetMv) {
  return !isnan(dryMv) && !isnan(wetMv) && fabsf(wetMv - dryMv) >= SOIL_CAL_MIN_SPAN_MV;
}

// ---- Detección de fallas del sensor de suelo --------------------------------
// Objetivo: que un cable suelto no se lea como "tierra seca". Límites elegidos con el registro
// del 26-27 dic 2026: tierra 948-1243 mV, aire 2694 mV, agua 968 mV y falla real ~2966 mV.
constexpr float SOIL_MIN_VALID_MV = 700.0f;    // menos que esto: sin alimentación o cable suelto
constexpr float SOIL_MAX_VALID_MV = 2780.0f;   // más que esto: por encima del aire, no es tierra
constexpr float SOIL_MAX_SPREAD_MV = 500.0f;   // entre muestras de una lectura: normal 49-136 (280 al tocar la maceta), cable suelto 1523
constexpr float SOIL_MAX_RISE_MV = 400.0f;     // la tierra no se seca de golpe entre dos lecturas
constexpr int   SOIL_GOOD_TO_RECOVER = 6;      // lecturas buenas seguidas para volver a confiar (1 min)

enum class SoilStatus { Ok, Range, Noise, Jump, Recovering };

inline const char *soilStatusName(SoilStatus s) {
  switch (s) {
    case SoilStatus::Ok:         return "OK";
    case SoilStatus::Range:      return "E_RANGO";
    case SoilStatus::Noise:      return "E_RUIDO";
    case SoilStatus::Jump:       return "E_SALTO";
    case SoilStatus::Recovering: return "E_ESPERA";
  }
  return "";
}

inline bool soilInRange(float mv) {
  return !isnan(mv) && mv >= SOIL_MIN_VALID_MV && mv <= SOIL_MAX_VALID_MV;
}

// Revisa cada lectura. Una sola mala alcanza para marcar falla; para salir hacen falta
// SOIL_GOOD_TO_RECOVER buenas seguidas, porque un cable flojo va y viene.
// Solo se mira el salto hacia arriba: hacia abajo es un riego, que sí es de golpe.
struct SoilGuard {
  float ref = NAN;   // última lectura confiable, suavizada
  int good = SOIL_GOOD_TO_RECOVER;

  SoilStatus check(float mv, float spreadMv) {
    SoilStatus bad = SoilStatus::Ok;
    if (!soilInRange(mv)) bad = SoilStatus::Range;
    else if (spreadMv > SOIL_MAX_SPREAD_MV) bad = SoilStatus::Noise;
    else if (!isnan(ref) && mv - ref > SOIL_MAX_RISE_MV) bad = SoilStatus::Jump;
    if (bad != SoilStatus::Ok) { good = 0; return bad; }
    if (good < SOIL_GOOD_TO_RECOVER && ++good < SOIL_GOOD_TO_RECOVER) return SoilStatus::Recovering;
    ref = isnan(ref) ? mv : 0.2f * mv + 0.8f * ref;
    return SoilStatus::Ok;
  }
  void reset() { ref = NAN; good = SOIL_GOOD_TO_RECOVER; }
};
