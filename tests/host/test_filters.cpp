// Tests en la PC de la lógica pura del firmware (filtros y calibración del suelo).
// No necesitan la placa ni PlatformIO:
//   g++ -std=c++17 -Wall -Wextra -Ilib/common/src tests/host/test_filters.cpp -o /tmp/test_filters && /tmp/test_filters
// o simplemente: make test
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include "filters.h"
#include "soil.h"
#include "riego.h"

static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; std::printf("FALLA %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

static void test_trimmed_mean() {
  uint32_t v[] = {5, 1, 4, 2, 3};
  CHECK_NEAR(trimmedMean(v, 5, 0), 3.0f, 1e-6);
  CHECK(v[0] == 1 && v[4] == 5);  // queda ordenado

  uint32_t spikes[] = {1000, 1001, 999, 4095, 0, 1000, 1002, 998};
  CHECK_NEAR(trimmedMean(spikes, 8, 1), 1000.0f, 1e-3);  // los picos 0 y 4095 se descartan

  uint32_t few[] = {10, 20};
  CHECK_NEAR(trimmedMean(few, 2, 1), 15.0f, 1e-6);  // trim demasiado grande: no recorta

  uint32_t none[1] = {0};
  CHECK(std::isnan(trimmedMean(none, 0, 0)));  // sin muestras: NAN en vez de dividir por cero
}

static void test_ema() {
  Ema e(0.2f);
  CHECK(std::isnan(e.value));
  CHECK_NEAR(e.update(100), 100.0f, 1e-6);       // la primera muestra se toma tal cual
  CHECK_NEAR(e.update(200), 120.0f, 1e-4);       // 0.2*200 + 0.8*100
  CHECK_NEAR(e.update(NAN), 120.0f, 1e-4);       // una lectura fallida no lo mueve
  e.reset();
  CHECK(std::isnan(e.value));
  CHECK(std::isnan(Ema(0.5f).update(NAN)));      // empieza vacío y una falla no lo llena
}

static void test_soil_percent() {
  SoilCal none;
  CHECK(!none.valid());
  CHECK(std::isnan(soilPercent(none, 1500)));

  SoilCal down;  // resistivo/capacitivo típicos: baja con la humedad
  down.dryMv = 2800; down.wetMv = 1200;
  CHECK(down.valid());
  CHECK_NEAR(soilPercent(down, 2800), 0.0f, 1e-4);
  CHECK_NEAR(soilPercent(down, 1200), 100.0f, 1e-4);
  CHECK_NEAR(soilPercent(down, 2000), 50.0f, 1e-4);
  CHECK_NEAR(soilPercent(down, 3300), 0.0f, 1e-4);   // más seco que la calibración
  CHECK_NEAR(soilPercent(down, 500), 100.0f, 1e-4);  // más mojado que la calibración
  CHECK(std::isnan(soilPercent(down, NAN)));

  SoilCal up;  // sensor que sube con la humedad
  up.dryMv = 400; up.wetMv = 2400;
  CHECK_NEAR(soilPercent(up, 1400), 50.0f, 1e-4);

  SoilCal half;
  half.dryMv = 2000;
  CHECK(!half.valid());
}

static void test_cal_acceptable() {
  CHECK(soilCalAcceptable(2800, 1200));
  CHECK(soilCalAcceptable(400, 600));        // justo 200 mV
  CHECK(!soilCalAcceptable(2000, 1900));     // casi iguales: cable suelto o sensor fuera
  CHECK(!soilCalAcceptable(NAN, 1200));      // se borró la calibración a mitad de camino
  CHECK(!soilCalAcceptable(2800, NAN));
}

static SoilStatus feed(SoilGuard &g, float mv) { return g.check(mv, 60.0f); }

static void test_soil_guard() {
  // Falla real del 27 dic 2026, 11:56 a 11:59: el contacto iba y venía.
  SoilGuard g;
  for (float mv : {1099.0f, 1113.0f, 1128.0f}) CHECK(feed(g, mv) == SoilStatus::Ok);
  CHECK(feed(g, 2911) == SoilStatus::Range);
  CHECK(feed(g, 1098) == SoilStatus::Recovering);   // una buena no alcanza
  CHECK(feed(g, 636) == SoilStatus::Range);
  CHECK(feed(g, 1956) == SoilStatus::Jump);         // dentro del rango, pero salto imposible
  CHECK(feed(g, 2966) == SoilStatus::Range);
  for (int i = 0; i < SOIL_GOOD_TO_RECOVER - 1; i++) CHECK(feed(g, 1120) == SoilStatus::Recovering);
  CHECK(feed(g, 1120) == SoilStatus::Ok);

  CHECK(feed(g, 948) == SoilStatus::Ok);            // riego: baja de golpe y es válido
  CHECK(feed(g, 2694) == SoilStatus::Jump);         // sacado de la tierra
  CHECK(g.check(1000, SOIL_MAX_SPREAD_MV + 1) == SoilStatus::Noise);
  CHECK(g.check(NAN, 0) == SoilStatus::Range);

  g.reset();
  CHECK(feed(g, 2694) == SoilStatus::Ok);           // recién prendido al aire: no hay referencia
  for (float mv = 1100; mv < 2600; mv += 1) { if (mv == 1100) g.reset(); CHECK(feed(g, mv) == SoilStatus::Ok); }  // secado lento
}

static void test_riego() {
  RiegoMachine r(70, 60, 5);
  CHECK(r.update(NAN) == Riego::SinDato);
  CHECK(r.update(95) == Riego::Ok);
  CHECK(r.update(70) == Riego::Ok);
  CHECK(r.update(69) == Riego::Pronto);
  CHECK(r.update(72) == Riego::Pronto);     // histéresis: no titila alrededor de 70
  CHECK(r.update(59) == Riego::Regar);
  CHECK(r.update(64) == Riego::Regar);
  CHECK(r.update(NAN) == Riego::SinDato);   // falla del sensor: no pide riego
  CHECK(r.update(64) == Riego::Regar);      // y al volver recuerda dónde estaba
  CHECK(r.update(66) == Riego::Pronto);
  CHECK(r.update(75) == Riego::Ok);
  CHECK(r.update(40) == Riego::Regar);
  CHECK(r.update(95) == Riego::Ok);         // riego: pasa directo a OK
  // Caso real del 28 dic 2026: placa recién prendida con el sensor mal clavado un par de minutos.
  RiegoMachine c(70, 60, 5, 60);
  for (int i = 0; i < 12; i++) CHECK(c.update(25) == Riego::SinDato);
  CHECK(c.update(76) == Riego::Ok);
  for (int i = 0; i < 59; i++) CHECK(c.update(50) == Riego::Ok);    // todavía sin confirmar
  CHECK(c.update(50) == Riego::Regar);                              // 10 min sostenidos
  CHECK(c.update(90) == Riego::Ok);                                 // riego: enseguida
  for (int i = 0; i < 59; i++) c.update(50);
  CHECK(c.update(90) == Riego::Ok);                                 // se corta y la cuenta vuelve a cero
  CHECK(c.update(50) == Riego::Ok);

  RiegoMachine fresh(70, 60, 5);
  CHECK(fresh.update(62) == Riego::Pronto); // recién prendido, sin historia
}

int main() {
  test_riego();
  test_soil_guard();
  test_trimmed_mean();
  test_ema();
  test_soil_percent();
  test_cal_acceptable();
  std::printf("%d de %d chequeos OK\n", checks - failures, checks);
  return failures ? 1 : 0;
}
