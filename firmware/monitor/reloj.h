// Hora del nodo por Wi-Fi (NTP). Sin módulo RTC por ahora: si la placa arranca sin red,
// no sabe la hora hasta conectarse, y mientras tanto los grados-día no avanzan.
#pragma once
#include <Arduino.h>
#include <time.h>

void startClock();               // conecta el Wi-Fi y pide la hora a servidores NTP (no bloquea)
bool clockValid();               // true cuando ya tiene la hora real
bool localNow(struct tm &out);   // hora local (TZ_INFO de config.h); false si todavía no hay hora
void keepWifi();                 // si no hay red, vuelve a intentar (30 s, 1, 2, 4 y después cada 5 min)
String wifiSummary();            // señal, cortes y motivo del último, para la página
void reportClockStatus();        // avisa por serial cuando se conecta/desconecta el Wi-Fi o llega la hora
