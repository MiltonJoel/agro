// Sin dependencias de Arduino, así se prueba en la PC (tests/host/test_agro.cpp).
#include <math.h>
#include "agro.h"

const char *dhtStatus(float tC, float hr) {
  if (isnan(tC) || isnan(hr)) return "SIN_DATO";
  if (hr < DHT_HR_MIN) return "HR_BAJA";
  if (hr > DHT_HR_MAX) return "HR_ALTA";
  return "OK";
}

float vpdKpa(float tC, float hr) {
  if (isnan(tC) || isnan(hr)) return NAN;
  float es = 0.6108f * expf(17.27f * tC / (tC + 237.3f));  // presión de saturación (kPa)
  return es * (1.0f - hr / 100.0f);                          // lo que le falta al aire
}

float dewPointC(float tC, float hr) {
  if (isnan(tC) || isnan(hr) || hr <= 0) return NAN;
  float g = logf(hr / 100.0f) + 17.27f * tC / (237.7f + tC);
  return 237.7f * g / (17.27f - g);
}

float gddDay(float tmaxC, float tminC, float tbaseC) {
  if (isnan(tmaxC) || isnan(tminC)) return 0;
  return fmaxf(0.0f, (tmaxC + tminC) / 2.0f - tbaseC);
}
