// Configuración del módulo A (nodo de monitoreo): pines y qué sensores están conectados.
#pragma once
#include <Arduino.h>

// ---- Sensores habilitados -------------------------------------------------
// Ponelos en 1 a medida que los vas cableando. Un sensor en 0 aparece vacío en el CSV,
// así no se confunde ruido de un pin flotante con una lectura real.
#define USE_SOIL_CAP 1   // sensor capacitivo v2.0.0 (principal), fijo a 3V3
#define USE_SOIL_RES 0   // sensor resistivo (nivel de agua): pausado, queda para el módulo C o el experimento de deriva
#define USE_DHT   1   // DHT11 (temperatura y humedad del aire)
#define USE_LM35  1   // LM35DZ (segunda temperatura)
#define USE_LDR   1   // fotoresistencia + 10 kΩ

// ---- Pines ----------------------------------------------------------------
constexpr uint8_t PIN_CAP_SIGNAL  = 34;  // AOUT del capacitivo, ADC1, solo entrada
constexpr uint8_t PIN_RES_SIGNAL  = 35;  // señal del resistivo, ADC1, solo entrada
constexpr uint8_t PIN_RES_POWER   = 25;  // alimenta el resistivo (solo al medir, o siempre en semana 2)
constexpr uint8_t PIN_DHT         = 4;
constexpr uint8_t PIN_LM35        = 36;  // "VP" en la placa, ADC1
constexpr uint8_t PIN_LDR         = 39;  // "VN" en la placa, ADC1
constexpr uint8_t PIN_BUTTON      = 23;  // a GND, con pull-up interno
constexpr uint8_t PIN_LED_BUILTIN = 2;   // LED azul: parpadea en cada lectura
constexpr uint8_t PIN_I2C_SDA     = 21;  // LCD 1602 con adaptador I2C (y el RTC DS3231, si se usa)
constexpr uint8_t PIN_I2C_SCL     = 22;

// ---- Tiempos y filtros ----------------------------------------------------
constexpr uint32_t SAMPLE_PERIOD_MS = 10000;  // una fila de CSV cada 10 s
constexpr uint32_t FIRST_SAMPLE_MS  = 2000;   // el DHT11 tarda ~1-2 s en dar datos al encender
constexpr uint32_t SOIL_SETTLE_MS   = 50;     // espera tras energizar el sensor
constexpr size_t   ADC_SAMPLES      = 16;     // muestras por lectura
constexpr size_t   ADC_TRIM         = 3;      // descartadas en cada extremo
constexpr float    EMA_ALPHA        = 0.2f;
constexpr uint32_t LCD_ROTAR_MS     = 4000;   // cada cuánto cambia la línea de abajo del LCD
constexpr uint32_t LCD_REINTENTO_MS = 30000;  // sin LCD: cada cuánto se lo vuelve a buscar

// ---- Hora y cultivo -------------------------------------------------------
#define TZ_INFO "<-03>3"                      // Argentina: UTC-3, sin horario de verano
constexpr float T_BASE_C = 10.0f;             // temperatura base de la albahaca para grados-día

// ---- Registro en la placa y red ---------------------------------------------
constexpr uint32_t LOG_PERIOD_MS = 60000;         // una fila guardada en la flash por minuto
constexpr size_t   LOG_MAX_BYTES = 600 * 1024;    // al pasar esto, el archivo rota (quedan dos)
#define OTA_HOSTNAME "nodo-agro"                   // nombre en la red: http://nodo-agro.local/

// ---- Aviso de riego ----------------------------------------------------------
// PROVISORIOS: salen de la calibración aire/agua, no de esta maceta. Cuando la tierra esté seca
// a 4-5 cm, calibrar en la maceta, elegir los límites reales y poner RIEGO_PROVISORIO en false.
constexpr float RIEGO_PRONTO_PCT = 70.0f;   // debajo de esto: PRONTO
constexpr float RIEGO_REGAR_PCT  = 60.0f;   // debajo de esto: REGAR
constexpr float RIEGO_HIST_PCT   = 5.0f;    // para volver atrás hay que superar el límite por esto
constexpr int   RIEGO_CONFIRMAR  = 60;      // lecturas seguidas para pasar a PRONTO o REGAR (10 min)
constexpr bool  RIEGO_PROVISORIO = true;    // la página avisa que todavía no son definitivos
