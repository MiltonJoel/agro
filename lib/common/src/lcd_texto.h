// Textos del LCD 1602 (16 caracteres por línea). Sin dependencias de Arduino: se prueba en la PC.
//   Línea de arriba: siempre el aviso de riego.
//   Línea de abajo: rota entre suelo, aire y luz.
// El LCD no tiene tildes, por eso "ESTA" sin acento. Decimales con coma, como en la página.
#pragma once
#include <math.h>
#include <stdio.h>
#include "riego.h"

constexpr int LCD_COLS = 16;
constexpr int LCD_PANTALLAS = 3;  // cuántas versiones de la línea de abajo hay

inline const char *lcdAvisoRiego(Riego r) {
  switch (r) {
    case Riego::Ok:     return "NO NECESITA AGUA";
    case Riego::Pronto: return "SE ESTA SECANDO";
    case Riego::Regar:  return "NECESITA RIEGO";
    default:            return "SIN DATO SUELO";   // sensor con falla o sin calibrar
  }
}

// Cambia el punto decimal por coma.
inline void lcdComa(char *s) {
  for (; *s; s++)
    if (*s == '.') *s = ',';
}

// Lo que se muestra abajo. dht es el estado de dhtStatus(): "OK", "SIN_DATO", "HR_BAJA" o "HR_ALTA".
struct LcdDatos {
  float soilPct = NAN, tC = NAN, hr = NAN, vpd = NAN, luzPct = NAN, gdd = NAN;
  const char *dht = "SIN_DATO";
};

// Escribe en out (al menos LCD_COLS + 1 bytes) la línea de abajo número n (0, 1 o 2).
inline void lcdLineaAbajo(int n, const LcdDatos &d, char *out) {
  char a[8], b[8];
  switch (n % LCD_PANTALLAS) {
    case 0:  // "Suelo 58% 24,1C"
      if (isnan(d.soilPct)) snprintf(a, sizeof a, "--");
      else snprintf(a, sizeof a, "%d", (int)lroundf(d.soilPct));
      if (isnan(d.tC)) snprintf(b, sizeof b, "--");
      else snprintf(b, sizeof b, "%.1f", d.tC);
      snprintf(out, LCD_COLS + 1, "Suelo %s%% %sC", a, b);
      break;
    case 1:  // "HR73% VPD 0,64"; con la HR fuera de rango el VPD no se muestra como dato
      if (d.dht[0] == 'S' || isnan(d.hr)) snprintf(out, LCD_COLS + 1, "DHT11 sin dato");
      else if (d.dht[0] == 'H') snprintf(out, LCD_COLS + 1, "HR%s VPD N/A", d.dht[3] == 'B' ? "<20%" : ">90%");
      else snprintf(out, LCD_COLS + 1, "HR%d%% VPD %.2f", (int)lroundf(d.hr), d.vpd);
      break;
    default:  // "Luz 71% GD 65"
      if (isnan(d.luzPct)) snprintf(a, sizeof a, "--");
      else snprintf(a, sizeof a, "%d", (int)lroundf(d.luzPct));
      if (isnan(d.gdd)) snprintf(b, sizeof b, "--");
      else snprintf(b, sizeof b, "%d", (int)lroundf(d.gdd));
      snprintf(out, LCD_COLS + 1, "Luz %s%% GD %s", a, b);
      break;
  }
  lcdComa(out);
}
