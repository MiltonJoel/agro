#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "pantalla.h"
#include "config.h"

static LiquidCrystal_I2C *lcd = nullptr;
static uint8_t addr = 0;                 // 0 = no encontrado
static Riego riegoActual = Riego::SinDato;
static LcdDatos datos;
static int pantalla = 0;
static char arriba[LCD_COLS + 1] = "", abajo[LCD_COLS + 1] = "";

// ¿Hay algo que conteste en esta dirección?
static bool responde(uint8_t a) {
  Wire.beginTransmission(a);
  return Wire.endTransmission() == 0;
}

// Recorre el bus y devuelve la primera dirección de un adaptador de LCD (chip PCF8574 o PCF8574A).
// Además imprime todo lo que encuentra, por si el RTC u otro módulo también está en el bus.
static uint8_t escanear() {
  uint8_t encontrado = 0;
  Serial.print("# I2C: escaneo:");
  for (uint8_t a = 1; a < 127; a++) {
    if (!responde(a)) continue;
    Serial.printf(" 0x%02X", a);
    bool esLcd = (a >= 0x20 && a <= 0x27) || (a >= 0x38 && a <= 0x3F);
    if (esLcd && !encontrado) encontrado = a;
  }
  Serial.println(encontrado ? "" : " (ningun LCD)");
  return encontrado;
}

// Escribe una línea completa, rellenando con espacios para borrar lo que había antes.
static void escribir(int fila, const char *texto, char *ultimo) {
  if (!strcmp(texto, ultimo)) return;  // igual que lo que ya se ve: no tocar (evita parpadeo)
  char linea[LCD_COLS + 1];
  snprintf(linea, sizeof linea, "%-16s", texto);
  lcd->setCursor(0, fila);
  lcd->print(linea);
  strcpy(ultimo, texto);
}

static void iniciar(uint8_t a) {
  if (lcd) delete lcd;
  lcd = new LiquidCrystal_I2C(a, LCD_COLS, 2);
  lcd->init();
  lcd->backlight();
  addr = a;
  arriba[0] = abajo[0] = '\0';
  char saludo[LCD_COLS + 1];
  snprintf(saludo, sizeof saludo, "LCD en 0x%02X", a);
  escribir(0, "Nodo agro", arriba);
  escribir(1, saludo, abajo);
  Serial.printf("# LCD: encontrado en 0x%02X\n", a);
}

void pantallaBegin() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setTimeOut(20);  // ms: si el bus se cuelga, que no frene las mediciones
  uint8_t a = escanear();
  if (a) iniciar(a);
  else Serial.println("# LCD: no encontrado, se sigue midiendo sin pantalla");
}

void pantallaSet(Riego r, const LcdDatos &d) {
  riegoActual = r;
  datos = d;
}

void pantallaLoop() {
  static uint32_t ultimoCambio = 0, ultimoIntento = 0;
  uint32_t ahora = millis();

  if (!addr) {
    // Sin LCD: buscarlo de nuevo cada 30 s, por si se conectó después de arrancar.
    if (ahora - ultimoIntento < LCD_REINTENTO_MS) return;
    ultimoIntento = ahora;
    uint8_t a = escanear();
    if (a) iniciar(a);
    return;
  }
  if (ahora - ultimoCambio < LCD_ROTAR_MS) return;
  ultimoCambio = ahora;

  if (!responde(addr)) {  // se desconectó: dejar de escribir y volver a buscarlo
    Serial.println("# LCD: dejo de responder");
    addr = 0;
    ultimoIntento = ahora;
    return;
  }
  char linea[LCD_COLS + 1];
  lcdLineaAbajo(pantalla, datos, linea);
  pantalla = (pantalla + 1) % LCD_PANTALLAS;
  escribir(0, lcdAvisoRiego(riegoActual), arriba);
  escribir(1, linea, abajo);
}

String pantallaEstado() {
  if (!addr) return "LCD no encontrado (se sigue midiendo)";
  char s[24];
  snprintf(s, sizeof s, "LCD en 0x%02X", addr);
  return s;
}
