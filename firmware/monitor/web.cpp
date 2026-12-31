#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include "web.h"
#include "registro.h"
#include "reloj.h"
#include "config.h"
#include "common.h"
#include "secrets.h"
#include "pantalla.h"

static WebServer server(80);
static String header, lastRow;
static bool started = false, soilError = false;

void webSetHeader(const char *h) { header = h; }
void webSetLastRow(const String &row) { lastRow = row; }
void webSetSoilError(bool error) { soilError = error; }

// Separa una línea de CSV en sus campos (no hay comillas en nuestro CSV).
static int splitCsv(const String &line, String *out, int max) {
  int n = 0, start = 0;
  while (n < max) {
    int comma = line.indexOf(',', start);
    out[n++] = line.substring(start, comma < 0 ? line.length() : comma);
    if (comma < 0) break;
    start = comma + 1;
  }
  return n;
}

static void handleRoot() {
  String names[24], values[24];
  int nn = splitCsv(header, names, 24), nv = splitCsv(lastRow, values, 24);
  String html;
  html.reserve(3500);
  html += F("<!doctype html><html><head><meta charset='utf-8'>"
            "<meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<meta http-equiv='refresh' content='10'><title>Nodo agro</title>"
            "<style>body{font-family:sans-serif;margin:16px;max-width:520px}"
            "td{padding:4px 10px;border-bottom:1px solid #ddd}td:last-child{text-align:right;font-weight:bold}"
            "a{display:inline-block;margin-top:14px;padding:10px 14px;background:#2e7d32;color:#fff;"
            "text-decoration:none;border-radius:6px}.e{background:#c62828;color:#fff;padding:10px;border-radius:6px}"
            ".r{border:2px solid #333;padding:14px;border-radius:6px;font-size:22px}"
            "</style></head><body><h2>Nodo agro</h2>");
  String dht, riego, pct;
  for (int i = 0; i < nn && i < nv; i++) {
    if (names[i] == "dht_estado") dht = values[i];
    if (names[i] == "riego") riego = values[i];
    if (names[i] == "soil_pct") pct = values[i];
  }
  if (riego.length()) {
    // Lo dice en palabras, sin colores de semáforo. En el CSV quedan los códigos OK/PRONTO/REGAR/SIN_DATO.
    const char *aviso = riego == "OK"     ? "No necesita riego"
                      : riego == "PRONTO" ? "Todav&iacute;a no necesita riego, pero se est&aacute; secando"
                      : riego == "REGAR"  ? "Necesita riego"
                                          : "Sin dato: no se puede decidir el riego";
    html += String("<p class=r><b>") + aviso + "</b>";
    if (pct.length()) html += "<br><small>Humedad de suelo: " + pct + " %</small>";
    html += F("</p>");
    if (RIEGO_PROVISORIO)
      html += F("<p>L&iacute;mites de riego <b>provisorios</b>: falta calibrar en la maceta. "
                "Antes de regar, toc&aacute; la tierra a 4 o 5 cm.</p>");
  }
  if (soilError)
    html += F("<p class=e><b>ERROR_SENSOR</b>: la humedad de suelo no es confiable. "
              "Revis&aacute; los cables y que el sensor est&eacute; clavado.</p>");
  html += F("<table>");
  for (int i = 0; i < nn && i < nv; i++) {
    String v = values[i].length() ? values[i] : String("N/A");
    // HR fuera de lo que mide el DHT11: no mostrar como exacto un número que no lo es.
    if (dht == "HR_BAJA" || dht == "HR_ALTA") {
      if (names[i] == "hr_dht") v = dht == "HR_BAJA" ? "HR&lt;20" : "HR&gt;90";
      if (names[i] == "vpd_kpa" || names[i] == "rocio_c") v += " (aprox.)";
    }
    html += "<tr><td>" + names[i] + "</td><td>" + v + "</td></tr>";
  }
  html += F("</table><p>Registro guardado en la placa: ");
  html += String(logBytes() / 1024) + " KB. Se actualiza sola cada 10 s.</p>";
  html += "<p>" + wifiSummary() + "<br>" + pantallaEstado() + "</p>";
  html += F("<a href='/datos.csv'>Bajar CSV</a></body></html>");
  server.send(200, "text/html", html);
}

// Manda el archivo anterior (si existe) y el actual como un solo CSV, con un solo encabezado.
static void handleCsv() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.sendHeader("Content-Disposition", "attachment; filename=nodo_agro.csv");
  server.send(200, "text/csv", "");
  bool headerSent = false;
  for (const char *name : {LOG_FILE_OLD, LOG_FILE}) {
    File f = LittleFS.open(name, "r");
    if (!f) continue;
    String first = f.readStringUntil('\n');      // encabezado de este archivo
    if (!headerSent) { server.sendContent(first + "\n"); headerSent = true; }
    uint8_t buf[1024];
    while (size_t n = f.read(buf, sizeof buf)) server.sendContent((const char *)buf, n);
    f.close();
  }
  server.sendContent("");  // fin de la respuesta
}

static void start() {
  MDNS.begin(OTA_HOSTNAME);
  server.on("/", handleRoot);
  server.on("/datos.csv", handleCsv);
  server.begin();

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([] { Serial.println("# OTA: recibiendo firmware nuevo..."); });
  ArduinoOTA.onEnd([] { Serial.println("# OTA: listo, reiniciando"); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("# OTA: error %u\n", e); });
  ArduinoOTA.begin();
  MDNS.addService("http", "tcp", 80);
  Serial.printf("# WEB lista en http://%s/ (o http://%s.local/)\n",
                WiFi.localIP().toString().c_str(), OTA_HOSTNAME);
  started = true;
}

void webLoop() {
  if (!started) {
    if (WiFi.status() == WL_CONNECTED) start();  // se arranca recién cuando hay red
    return;
  }
  server.handleClient();
  ArduinoOTA.handle();
}
