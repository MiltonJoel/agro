#include <Arduino.h>
#include <WiFi.h>
#include "reloj.h"
#include "config.h"
#include "secrets.h"

static volatile int wifiDrops = 0;      // desconexiones o intentos fallidos desde el arranque
static volatile uint8_t lastReason = 0;  // motivo del último, según el ESP32

void startClock() {
  WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) {
    wifiDrops = wifiDrops + 1;
    lastReason = info.wifi_sta_disconnected.reason;
  }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);   // reintenta solo en algunos casos; de los demás se ocupa keepWifi()
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  // Se puede llamar antes de tener red: el cliente NTP sigue probando hasta que conecta.
  configTzTime(TZ_INFO, "pool.ntp.org", "time.google.com");
}

// Antes de sincronizar, el reloj del ESP32 arranca en 1970. Cualquier fecha posterior
// a noviembre de 2023 significa que ya llegó la hora real.
bool clockValid() { return time(nullptr) > 1700000000; }

bool localNow(struct tm &out) {
  if (!clockValid()) return false;
  time_t now = time(nullptr);
  localtime_r(&now, &out);
  return true;
}

// La librería reintenta una vez y después solo ante algunos motivos de error: si el router
// rechaza la conexión por otro, se rinde y el nodo queda aislado hasta reiniciarlo.
void keepWifi() {
  constexpr uint32_t FIRST_WAIT_MS = 30000, MAX_WAIT_MS = 300000;
  static uint32_t lastTry = 0, wait = FIRST_WAIT_MS;
  if (WiFi.status() == WL_CONNECTED) {
    lastTry = millis();
    wait = FIRST_WAIT_MS;
    return;
  }
  if (millis() - lastTry < wait) return;
  lastTry = millis();
  wait = min(wait * 2, MAX_WAIT_MS);
  Serial.printf("# WIFI sin red (motivo %u), reintentando\n", lastReason);
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

String wifiSummary() {
  String s = "Wi-Fi: " + String(WiFi.RSSI()) + " dBm, " + String(wifiDrops) + " cortes o intentos fallidos desde que arranc&oacute;";
  if (wifiDrops) s += " (&uacute;ltimo motivo: " + String(lastReason) + ")";
  return s;
}

void reportClockStatus() {
  static bool wasConnected = false, hadTime = false;
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected != wasConnected) {
    wasConnected = connected;
    if (connected) Serial.printf("# WIFI conectado, IP %s\n", WiFi.localIP().toString().c_str());
    else Serial.println("# WIFI desconectado (el nodo sigue midiendo)");
  }
  if (!hadTime && clockValid()) {
    hadTime = true;
    struct tm t;
    localNow(t);
    char buf[32];
    strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S", &t);
    Serial.printf("# HORA sincronizada por NTP: %s\n", buf);
  }
}
