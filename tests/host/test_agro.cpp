// Tests en la PC de las cuentas agronómicas (firmware/monitor/agro.cpp): make test
#include <cmath>
#include <cstdio>
#include <cstring>
#include "agro.h"

static int failures = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; std::printf("FALLA %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

static void test_vpd() {
  // es(25 °C) = 3.168 kPa (tabla de FAO-56); con HR 50 % el VPD es la mitad.
  CHECK_NEAR(vpdKpa(25.0f, 50.0f), 1.584f, 0.005f);
  CHECK_NEAR(vpdKpa(27.0f, 18.0f), 2.923f, 0.01f);   // la pieza con aire acondicionado
  CHECK_NEAR(vpdKpa(20.0f, 100.0f), 0.0f, 1e-6);     // aire saturado: sin déficit
  CHECK(std::isnan(vpdKpa(NAN, 50.0f)));             // DHT11 sin respuesta
  CHECK(std::isnan(vpdKpa(25.0f, NAN)));
}

static void test_dew_point() {
  CHECK_NEAR(dewPointC(20.0f, 100.0f), 20.0f, 0.01f);  // saturado: rocío = temperatura
  CHECK_NEAR(dewPointC(25.0f, 60.0f), 16.7f, 0.2f);
  CHECK_NEAR(dewPointC(27.0f, 18.0f), 0.6f, 0.2f);
  CHECK(std::isnan(dewPointC(25.0f, 0.0f)));           // ln(0) no existe
  CHECK(std::isnan(dewPointC(NAN, 50.0f)));
}

static void test_dht_status() {
  CHECK(!std::strcmp(dhtStatus(27, 45), "OK"));
  CHECK(!std::strcmp(dhtStatus(27, 20), "OK"));
  CHECK(!std::strcmp(dhtStatus(27, 90), "OK"));
  CHECK(!std::strcmp(dhtStatus(30, 11), "HR_BAJA"));
  CHECK(!std::strcmp(dhtStatus(20, 95), "HR_ALTA"));
  CHECK(!std::strcmp(dhtStatus(NAN, NAN), "SIN_DATO"));
  CHECK(!std::strcmp(dhtStatus(27, NAN), "SIN_DATO"));
}

static void test_gdd() {
  CHECK_NEAR(gddDay(30.0f, 20.0f, 10.0f), 15.0f, 1e-6);
  CHECK_NEAR(gddDay(12.0f, 4.0f, 10.0f), 0.0f, 1e-6);   // día frío: nunca negativo
  CHECK_NEAR(gddDay(NAN, 20.0f, 10.0f), 0.0f, 1e-6);
}

int main() {
  test_vpd();
  test_dew_point();
  test_gdd();
  test_dht_status();
  std::printf("%d/%d checks OK\n", checks - failures, checks);
  return failures ? 1 : 0;
}
