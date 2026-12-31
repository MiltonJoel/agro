// Tests en la PC de los textos del LCD (lib/common/src/lcd_texto.h): make test
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "lcd_texto.h"

static int failures = 0, checks = 0;
#define CHECK_STR(got, want) do { checks++; if (std::strcmp((got), (want))) { failures++; \
  std::printf("FALLA %s:%d  \"%s\" en vez de \"%s\"\n", __FILE__, __LINE__, (got), (want)); } } while (0)
#define CHECK(cond) do { checks++; if (!(cond)) { failures++; std::printf("FALLA %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main() {
  // Arriba: las cuatro frases entran en 16 caracteres.
  CHECK_STR(lcdAvisoRiego(Riego::Ok), "NO NECESITA AGUA");
  CHECK_STR(lcdAvisoRiego(Riego::Pronto), "SE ESTA SECANDO");
  CHECK_STR(lcdAvisoRiego(Riego::Regar), "NECESITA RIEGO");
  CHECK_STR(lcdAvisoRiego(Riego::SinDato), "SIN DATO SUELO");
  for (Riego r : {Riego::Ok, Riego::Pronto, Riego::Regar, Riego::SinDato}) CHECK(std::strlen(lcdAvisoRiego(r)) <= 16);

  char s[LCD_COLS + 1];
  LcdDatos d;
  d.soilPct = 58.3f; d.tC = 24.12f; d.hr = 73; d.vpd = 0.641f; d.luzPct = 71.4f; d.gdd = 65.2f; d.dht = "OK";
  lcdLineaAbajo(0, d, s); CHECK_STR(s, "Suelo 58% 24,1C");
  lcdLineaAbajo(1, d, s); CHECK_STR(s, "HR73% VPD 0,64");
  lcdLineaAbajo(2, d, s); CHECK_STR(s, "Luz 71% GD 65");
  lcdLineaAbajo(3, d, s); CHECK_STR(s, "Suelo 58% 24,1C");   // vuelve a empezar

  // HR fuera de rango: el VPD no se muestra como dato.
  d.dht = "HR_BAJA"; d.hr = 15;
  lcdLineaAbajo(1, d, s); CHECK_STR(s, "HR<20% VPD N/A");
  d.dht = "HR_ALTA"; d.hr = 95;
  lcdLineaAbajo(1, d, s); CHECK_STR(s, "HR>90% VPD N/A");

  // Sin datos: guiones, nunca "nan".
  LcdDatos vacio;
  lcdLineaAbajo(0, vacio, s); CHECK_STR(s, "Suelo --% --C");
  lcdLineaAbajo(1, vacio, s); CHECK_STR(s, "DHT11 sin dato");
  lcdLineaAbajo(2, vacio, s); CHECK_STR(s, "Luz --% GD --");

  // Valores extremos: nunca más de 16 caracteres.
  d.soilPct = 100; d.tC = -5.5f; d.luzPct = 100; d.gdd = 12345; d.dht = "OK"; d.hr = 100; d.vpd = 12.345f;
  for (int n = 0; n < LCD_PANTALLAS; n++) { lcdLineaAbajo(n, d, s); CHECK(std::strlen(s) <= 16); }

  std::printf("%d/%d checks OK\n", checks - failures, checks);
  return failures ? 1 : 0;
}
