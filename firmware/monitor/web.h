// Página web en la red de la casa y actualización de firmware por Wi-Fi (OTA).
//   http://<IP>/           valores actuales (se actualiza sola cada 10 s)
//   http://<IP>/datos.csv  todo el registro guardado en la placa
// También responde como http://nodo-agro.local/ si la PC o el celular soportan mDNS.
#pragma once
#include <Arduino.h>

void webSetHeader(const char *header);  // encabezado del CSV, para mostrar cada valor con su nombre
void webSetLastRow(const String &row);  // última fila medida
void webSetSoilError(bool error);        // muestra u oculta el cartel de ERROR_SENSOR
void webLoop();                         // llamar en cada vuelta de loop(): arranca y atiende el servidor y la OTA
