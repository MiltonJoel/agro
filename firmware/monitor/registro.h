// Registro de lecturas en la memoria flash de la placa (LittleFS), para no depender de la PC.
// Guarda una fila de CSV cada LOG_PERIOD_MS. Cuando el archivo pasa de LOG_MAX_BYTES,
// lo renombra a /datos_ant.csv (borrando el anterior) y empieza uno nuevo:
// a una fila por minuto quedan guardados entre los últimos 4 y 8 días.
#pragma once
#include <Arduino.h>

bool logBegin(const char *header);      // monta LittleFS (lo formatea si está vacío)
void logAppend(const String &row);      // agrega una fila (sin salto de línea al final)
size_t logBytes();                      // tamaño total guardado
extern const char *LOG_FILE;            // archivo actual
extern const char *LOG_FILE_OLD;        // archivo anterior
