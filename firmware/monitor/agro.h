// Cuentas agronómicas del módulo A: VPD, punto de rocío, grados-día.
// Acá solo se declaran; el código está en agro.cpp.
#pragma once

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
