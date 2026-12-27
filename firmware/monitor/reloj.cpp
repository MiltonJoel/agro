#include <Arduino.h>
#include <WiFi.h>
#include "reloj.h"
#include "config.h"
#include "secrets.h"

void startClock() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);   // si se corta, el ESP32 reintenta solo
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
