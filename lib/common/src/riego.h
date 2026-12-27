// Semáforo de riego con histéresis. Decide solo con la humedad de suelo (% del capacitivo):
// el VPD no participa, porque el DHT11 suele estar fuera de su rango de medición.
// Sin dependencias de Arduino (se prueba en la PC).
#pragma once
#include <math.h>

enum class Riego { SinDato, Ok, Pronto, Regar };

inline const char *riegoName(Riego r) {
  switch (r) {
    case Riego::SinDato: return "SIN_DATO";
    case Riego::Ok:      return "OK";
    case Riego::Pronto:  return "PRONTO";
    case Riego::Regar:   return "REGAR";
  }
  return "";
}

struct RiegoMachine {
  float prontoPct, regarPct, histPct;   // límites y margen para volver atrás
  Riego last = Riego::SinDato;          // último estado con dato válido
  RiegoMachine(float pronto, float regar, float hist) : prontoPct(pronto), regarPct(regar), histPct(hist) {}

  // Baja de estado apenas cruza el límite; para volver tiene que superarlo por histPct.
  // Con NAN (sensor con falla o sin calibrar) no recomienda nada, pero recuerda el estado.
  Riego update(float pct) {
    if (isnan(pct)) return Riego::SinDato;
    float regar = regarPct + (last == Riego::Regar ? histPct : 0.0f);
    float pronto = prontoPct + (last == Riego::Pronto || last == Riego::Regar ? histPct : 0.0f);
    last = pct < regar ? Riego::Regar : pct < pronto ? Riego::Pronto : Riego::Ok;
    return last;
  }
};
