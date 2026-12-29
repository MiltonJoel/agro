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
  int confirm;                          // lecturas seguidas para pasar a un estado más seco
  int pending = 0;
  RiegoMachine(float pronto, float regar, float hist, int confirmReads = 1)
      : prontoPct(pronto), regarPct(regar), histPct(hist), confirm(confirmReads) {}

  // Baja de estado apenas cruza el límite; para volver tiene que superarlo por histPct.
  // La tierra se seca de a poco: un estado más seco tiene que sostenerse `confirm` lecturas.
  // Si no, manipular el sensor daría un REGAR falso. A uno más húmedo se pasa enseguida.
  // Con NAN (sensor con falla o sin calibrar) no recomienda nada, pero recuerda el estado.
  Riego update(float pct) {
    if (isnan(pct)) { pending = 0; return Riego::SinDato; }
    float regar = regarPct + (last == Riego::Regar ? histPct : 0.0f);
    float pronto = prontoPct + (last == Riego::Pronto || last == Riego::Regar ? histPct : 0.0f);
    Riego next = pct < regar ? Riego::Regar : pct < pronto ? Riego::Pronto : Riego::Ok;
    // Recién prendido (last = SinDato), si arranca seco dice SIN_DATO hasta confirmarlo.
    if (next > last && next != Riego::Ok && ++pending < confirm) return last;
    pending = 0;
    last = next;
    return last;
  }
};
