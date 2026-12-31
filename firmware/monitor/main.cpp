// Módulo A, Fase 1: sensado del nodo.
// Lee humedad de suelo (sensor capacitivo v2.0.0, fijo a 3V3), DHT11, LM35 y luz,
// y escribe una fila de CSV por serial cada 10 s. Las líneas que empiezan con '#'
// son mensajes, no datos: el script tools/log_serial.py las ignora.
//
// Calibración del suelo (dos puntos, se guarda en la flash con Preferences):
//   botón (GPIO23) o tecla 'c' -> paso 1: sensor en tierra seca -> botón
//                              -> paso 2: tierra recién regada  -> botón -> guardado
// Otras teclas por serial: 'p' muestra la calibración y los grados-día, 'b' borra la calibración,
// 'q' cancela, 'g' pone los grados-día en cero (usalo el día que plantás),
// 'h' vuelve a imprimir el encabezado del CSV.
#include <Arduino.h>
#include <Preferences.h>
#include "common.h"
#include "filters.h"
#include "soil.h"
#include "riego.h"
#include "config.h"
#include "agro.h"
#include "reloj.h"
#include "registro.h"
#include "web.h"
#include "pantalla.h"

#if USE_DHT
#include <DHT.h>
DHT dht(PIN_DHT, DHT11);
#endif

// ---- Estado ---------------------------------------------------------------
Preferences prefs;
Ema soilEma(EMA_ALPHA);
Ema lm35Ema(EMA_ALPHA);  // el LM35 leído por el ADC del ESP32 salta ±2-3 °C entre lecturas

SoilCal cal;
RiegoMachine riego(RIEGO_PRONTO_PCT, RIEGO_REGAR_PCT, RIEGO_HIST_PCT, RIEGO_CONFIRMAR);
SoilGuard soilGuard;     // detecta cable suelto o sensor fuera de la tierra (soil.h)

enum class CalStep { Idle, WaitDry, WaitWet };
CalStep calStep = CalStep::Idle;

// ---- Sensores -------------------------------------------------------------
// El capacitivo está siempre alimentado (no tiene metal expuesto, no se corroe),
// así que solo se lee. Su salida es inversa: más seco = más voltaje.
float readSoilMv(float *spread = nullptr) {
  return readMilliVoltsFiltered(PIN_CAP_SIGNAL, ADC_SAMPLES, ADC_TRIM, spread);
}

// LM35: 10 mV por °C. Con atenuación 0 dB el ADC mide ~0-950 mV con más resolución.
float readLm35C() {
  return readMilliVoltsFiltered(PIN_LM35, 32, 8) / 10.0f;  // más muestras: su señal es ruidosa
}

// ---- Grados-día -----------------------------------------------------------
// Lleva la T máxima y mínima del día en curso (según la hora NTP). Cuando cambia el día,
// suma los grados-día del día que terminó al acumulado. Todo se guarda en la flash,
// así un reinicio no pierde el acumulado. Si la placa estuvo apagada, esos días no suman.
struct GddState {
  int32_t day = 0;     // día en curso como AAAAMMDD; 0 = todavía ninguno
  float tmax = NAN;
  float tmin = NAN;
  float acum = 0;      // grados-día acumulados desde la última 'g'
} gdd;

void loadGdd() {
  gdd = GddState();
  if (!prefs.begin("gdd", true)) return;  // primer arranque: todavía no hay nada guardado
  gdd.day = prefs.getInt("day", 0);
  gdd.tmax = prefs.getFloat("tmax", NAN);
  gdd.tmin = prefs.getFloat("tmin", NAN);
  gdd.acum = prefs.getFloat("acum", 0);
  prefs.end();
}

// Solo se llama cuando algo cambió (pocas veces por día), para no gastar la flash.
void saveGdd() {
  prefs.begin("gdd", false);
  prefs.putInt("day", gdd.day);
  prefs.putFloat("tmax", gdd.tmax);
  prefs.putFloat("tmin", gdd.tmin);
  prefs.putFloat("acum", gdd.acum);
  prefs.end();
}

void printGdd() {
  Serial.printf("# GDD acumulados=%.1f  hoy: Tmax=%.1f Tmin=%.1f (base %.0f C)\n",
                gdd.acum, gdd.tmax, gdd.tmin, T_BASE_C);
}

void updateGdd(const struct tm &now, float tC) {
  if (isnan(tC)) return;
  int32_t today = (now.tm_year + 1900) * 10000 + (now.tm_mon + 1) * 100 + now.tm_mday;
  bool changed = false;
  if (today != gdd.day) {
    if (gdd.day != 0 && !isnan(gdd.tmax)) {
      float g = gddDay(gdd.tmax, gdd.tmin, T_BASE_C);
      gdd.acum += g;
      Serial.printf("# GDD dia %ld cerrado: Tmax=%.1f Tmin=%.1f -> %.1f grados-dia\n",
                    (long)gdd.day, gdd.tmax, gdd.tmin, g);
    }
    gdd.day = today;
    gdd.tmax = gdd.tmin = tC;
    changed = true;
  } else {
    if (tC > gdd.tmax) { gdd.tmax = tC; changed = true; }
    if (tC < gdd.tmin) { gdd.tmin = tC; changed = true; }
  }
  if (changed) saveGdd();
}

// ---- CSV ------------------------------------------------------------------
// El script tools/log_serial.py conoce este encabezado: si cambia, actualizalo allá también.
const char *CSV_HEADER = "ms,soil_mv,soil_ema_mv,soil_pct,t_dht_c,hr_dht,t_lm35_c,luz_mv,luz_pct,vpd_kpa,rocio_c,hora_esp,tmax_hoy,tmin_hoy,gdd_acum,soil_disp,soil_estado,dht_estado,riego";
void printHeader() { Serial.println(CSV_HEADER); }

// ---- Calibración ----------------------------------------------------------
void loadCal() {
  cal = SoilCal();
  // En el primer arranque el espacio "cap" todavía no existe: abrirlo en solo lectura
  // falla, y eso solo significa "sin calibrar".
  if (!prefs.begin("cap", true)) return;
  cal.dryMv = prefs.getFloat("dry", NAN);
  cal.wetMv = prefs.getFloat("wet", NAN);
  prefs.end();
}

void saveCal() {
  prefs.begin("cap", false);
  prefs.putFloat("dry", cal.dryMv);
  prefs.putFloat("wet", cal.wetMv);
  prefs.end();
}

void printCal() {
  if (cal.valid())
    Serial.printf("# CAL seco=%.0f mV  mojado=%.0f mV\n", cal.dryMv, cal.wetMv);
  else
    Serial.println("# CAL sin calibrar (soil_pct queda vacio). Presiona el boton para calibrar.");
}

// Promedia varias lecturas para que el punto de calibración sea estable.
float captureCalPoint() {
  float sum = 0;
  for (int i = 0; i < 5; i++) { sum += readSoilMv(); delay(200); }
  return sum / 5;
}

void calAdvance() {
  switch (calStep) {
    case CalStep::Idle:
      Serial.println("# CAL paso 1/2: clava el sensor en tierra SECA y presiona el boton");
      calStep = CalStep::WaitDry;
      break;
    case CalStep::WaitDry:
      cal.dryMv = captureCalPoint();
      Serial.printf("# CAL seco = %.0f mV\n", cal.dryMv);
      Serial.println("# CAL paso 2/2: regá la maceta (o usa tierra recien regada) y presiona el boton");
      calStep = CalStep::WaitWet;
      break;
    case CalStep::WaitWet: {
      float wet = captureCalPoint();
      Serial.printf("# CAL mojado = %.0f mV\n", wet);
      if (!soilInRange(cal.dryMv) || !soilInRange(wet) || !soilCalAcceptable(cal.dryMv, wet)) {
        Serial.println("# CAL ERROR: lectura fuera de rango, o seco y mojado casi iguales (<200 mV). Revisa el cableado y repeti.");
        loadCal();  // vuelve a la calibración anterior
      } else {
        cal.wetMv = wet;
        saveCal();
        Serial.println("# CAL guardada en la flash");
      }
      calStep = CalStep::Idle;
      soilGuard.reset();  // se movió el sensor: la referencia anterior ya no vale
      soilEma.reset();
      printCal();
      break;
    }
  }
}

// Detecta el flanco de bajada del pulsador con antirrebote de 30 ms.
bool buttonPressed() {
  static bool stable = HIGH, lastRaw = HIGH;
  static uint32_t changedAt = 0;
  bool raw = digitalRead(PIN_BUTTON);
  if (raw != lastRaw) { lastRaw = raw; changedAt = millis(); }
  if (millis() - changedAt > 30 && raw != stable) {
    stable = raw;
    return stable == LOW;
  }
  return false;
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 'c': calAdvance(); break;
      case 'p': printCal(); printGdd(); break;
      case 'q':
        if (calStep != CalStep::Idle) { loadCal(); calStep = CalStep::Idle; Serial.println("# CAL cancelada"); }
        break;
      case 'b':
        prefs.begin("cap", false); prefs.clear(); prefs.end();
        calStep = CalStep::Idle;  // si había una calibración a medias, se cancela
        loadCal(); Serial.println("# CAL borrada");
        break;
      case 'g':
        gdd = GddState();
        saveGdd();
        Serial.println("# GDD en cero: empieza a contar desde hoy");
        break;
      case 'h': printHeader(); break;
    }
  }
}

// Agrega un valor a la fila, o deja la celda vacía si es NAN (sensor deshabilitado o con falla).
void addField(String &row, float v, int decimals) {
  row += ',';
  if (!isnan(v)) row += String(v, (unsigned int)decimals);
}

void sampleAndPrint() {
  float soilMv = NAN, soilEmaMv = NAN, soilPct = NAN, soilSpread = NAN;
  const char *soilState = "";
  bool stateChanged = false;
  float tDht = NAN, hrDht = NAN, tLm35 = NAN, luzMv = NAN, luzPct = NAN;

#if USE_SOIL_CAP
  // Con falla, el crudo se registra igual, pero no entra al filtro y el % queda vacío:
  // así ninguna decisión de riego puede usar una lectura mala.
  static SoilStatus lastStatus = SoilStatus::Ok;
  soilMv = readSoilMv(&soilSpread);
  SoilStatus status = soilGuard.check(soilMv, soilSpread);
  soilState = soilStatusName(status);
  if (status == SoilStatus::Ok) {
    if (lastStatus != SoilStatus::Ok) soilEma.reset();  // al volver, arranca de la lectura nueva
    soilEmaMv = soilEma.update(soilMv);
    soilPct = soilPercent(cal, soilEmaMv);
  }
  bool wasOk = lastStatus == SoilStatus::Ok, isOk = status == SoilStatus::Ok;
  stateChanged = wasOk != isOk;
  if (stateChanged)
    Serial.println(isOk ? "# SUELO: sensor OK otra vez" : "# SUELO: ERROR_SENSOR, revisa cables y que este clavado");
  webSetSoilError(!isOk);
  lastStatus = status;
#endif
#if USE_DHT
  tDht = dht.readTemperature();   // NAN si el DHT11 no responde
  hrDht = dht.readHumidity();
#endif
#if USE_LM35
  tLm35 = lm35Ema.update(readLm35C());
#endif
#if USE_LDR
  luzMv = readMilliVoltsFiltered(PIN_LDR, ADC_SAMPLES, ADC_TRIM);
  luzPct = constrain(luzMv / 3300.0f * 100.0f, 0.0f, 100.0f);
#endif

  // La fila se arma completa y después va a tres lados: serial, página web y memoria.
  String row(millis());
  addField(row, soilMv, 0);
  addField(row, soilEmaMv, 0);
  addField(row, soilPct, 1);
  addField(row, tDht, 1);
  addField(row, hrDht, 0);
  addField(row, tLm35, 1);
  addField(row, luzMv, 0);
  addField(row, luzPct, 1);
  addField(row, vpdKpa(tDht, hrDht), 2);
  addField(row, dewPointC(tDht, hrDht), 1);

  // Hora del ESP32 y grados-día: vacíos hasta que llegue la hora por NTP.
  struct tm now;
  bool hasTime = localNow(now);
  row += ',';
  if (hasTime) {
    char buf[20];
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &now);
    row += buf;
    updateGdd(now, tDht);
  }
  addField(row, hasTime ? gdd.tmax : NAN, 1);
  addField(row, hasTime ? gdd.tmin : NAN, 1);
  addField(row, hasTime ? gdd.acum : NAN, 1);
  addField(row, soilSpread, 0);
  row += ',';
  row += soilState;
  row += ',';
#if USE_DHT
  row += dhtStatus(tDht, hrDht);
#endif

  // Aviso de riego: soilPct es NAN si el sensor falla, así que nunca pide riego con un dato malo.
  static Riego lastRiego = Riego::SinDato;
  Riego r = riego.update(soilPct);
  if (r != lastRiego) {
    Serial.printf("# RIEGO: %s\n", riegoName(r));
    lastRiego = r;
    stateChanged = true;
  }
  row += ',';
  row += riegoName(r);

  // Al LCD: arriba el aviso de riego, abajo rotan las lecturas (lo hace pantallaLoop()).
  LcdDatos lcd;
  lcd.soilPct = soilPct;
  lcd.tC = tDht;
  lcd.hr = hrDht;
  lcd.vpd = vpdKpa(tDht, hrDht);
  lcd.luzPct = luzPct;
  lcd.gdd = hasTime ? gdd.acum : NAN;
  lcd.dht = dhtStatus(tDht, hrDht);
  pantallaSet(r, lcd);

  Serial.println(row);
  webSetLastRow(row);
  static uint32_t lastLog = 0;
  static bool logged = false;
  // A la flash, una por minuto y además cada vez que cambia el aviso de riego o falla el sensor de suelo.
  if (!logged || stateChanged || millis() - lastLog >= LOG_PERIOD_MS) {
    logged = true;
    lastLog = millis();
    logAppend(row);
  }
}

// ---- Arduino --------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  pinMode(PIN_LED_BUILTIN, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_RES_POWER, OUTPUT);     // resistivo desconectado: GPIO25 queda en bajo
  digitalWrite(PIN_RES_POWER, LOW);

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_CAP_SIGNAL, ADC_11db);   // 0-3.1 V
  analogSetPinAttenuation(PIN_LDR, ADC_11db);
  analogSetPinAttenuation(PIN_LM35, ADC_0db);          // 0-0.95 V: suficiente hasta ~90 °C

#if USE_DHT
  dht.begin();
#endif

  pantallaBegin();   // antes que el Wi-Fi, así el LCD muestra algo desde el arranque
  loadCal();
  loadGdd();
  startClock();
  webSetHeader(CSV_HEADER);
  if (!logBegin(CSV_HEADER)) Serial.println("# REGISTRO: no se pudo abrir la memoria (se sigue midiendo)");
  Serial.printf("# modulo %s agro v%s - Fase 1 sensado\n", MODULE_NAME, AGRO_VERSION);
  Serial.printf("# sensores: capacitivo=%d dht11=%d lm35=%d luz=%d\n", USE_SOIL_CAP, USE_DHT, USE_LM35, USE_LDR);
  printCal();
  printGdd();
  printHeader();
}

void loop() {
  static uint32_t lastSample = 0;
  static bool first = true;

  handleSerial();
  keepWifi();
  reportClockStatus();
  webLoop();
  pantallaLoop();
  if (buttonPressed()) calAdvance();

  // La primera lectura espera FIRST_SAMPLE_MS desde el arranque: antes, el DHT11 todavía
  // no responde y la primera fila salía siempre sin temperatura ni humedad.
  // No mezclar lecturas periódicas con la calibración en curso.
  bool due = first ? millis() >= FIRST_SAMPLE_MS : millis() - lastSample >= SAMPLE_PERIOD_MS;
  if (calStep == CalStep::Idle && due) {
    first = false;
    lastSample = millis();
    digitalWrite(PIN_LED_BUILTIN, HIGH);
    sampleAndPrint();
    digitalWrite(PIN_LED_BUILTIN, LOW);
  }
}
