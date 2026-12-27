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
