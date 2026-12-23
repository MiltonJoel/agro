// Tests en la PC de la lógica pura del firmware (filtros y calibración del suelo).
// No necesitan la placa ni PlatformIO:
//   g++ -std=c++17 -Wall -Wextra -Ilib/common/src tests/host/test_filters.cpp -o /tmp/test_filters && /tmp/test_filters
// o simplemente: make test
#include <cmath>
#include <cstdio>
#include "filters.h"
#include "soil.h"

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

int main() {
  test_trimmed_mean();
  test_ema();
  test_soil_percent();
  test_cal_acceptable();
  std::printf("%d de %d chequeos OK\n", checks - failures, checks);
  return failures ? 1 : 0;
}
