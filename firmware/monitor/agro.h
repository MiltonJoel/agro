// Cuentas agronómicas del módulo A: VPD, punto de rocío, grados-día.
// Acá solo se declaran; el código está en agro.cpp.
#pragma once

// Estado de una lectura del DHT11:
//   "OK"         T y HR confiables
//   "SIN_DATO"   no respondió: T, HR, VPD y rocío quedan vacíos
//   "HR_BAJA"    HR menor a 20 %: la T sirve, pero la HR está fuera de lo que mide el sensor.
//                El VPD y el rocío son aproximados y no se usan para decidir el riego.
//   "HR_ALTA"    lo mismo, con HR mayor a 90 %
const char *dhtStatus(float tC, float hr);
constexpr float DHT_HR_MIN = 20.0f, DHT_HR_MAX = 90.0f;  // rango de medición del DHT11

// VPD (déficit de presión de vapor) en kPa, con T en °C y HR en %.
// Devuelve NAN si falta T o HR (por ejemplo, el DHT11 no respondió).
float vpdKpa(float tC, float hr);

// Punto de rocío en °C (fórmula de Magnus), con T en °C y HR en %.
// Es la temperatura a la que el aire se satura y aparece rocío sobre las hojas.
// Devuelve NAN si falta T o HR, o si HR es 0 (el logaritmo no existe).
float dewPointC(float tC, float hr);

// Grados-día de crecimiento de un día, con la T máxima y mínima del día y la
// temperatura base del cultivo (10 °C para albahaca). Nunca negativo.
float gddDay(float tmaxC, float tminC, float tbaseC);
