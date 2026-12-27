// Hora del nodo por Wi-Fi (NTP). Sin módulo RTC por ahora: si la placa arranca sin red,
// no sabe la hora hasta conectarse, y mientras tanto los grados-día no avanzan.
#pragma once
#include <time.h>

void startClock();               // conecta el Wi-Fi y pide la hora a servidores NTP (no bloquea)
bool clockValid();               // true cuando ya tiene la hora real
bool localNow(struct tm &out);   // hora local (TZ_INFO de config.h); false si todavía no hay hora
void reportClockStatus();        // avisa por serial cuando se conecta/desconecta el Wi-Fi o llega la hora
