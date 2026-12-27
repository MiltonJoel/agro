#include <LittleFS.h>
#include "registro.h"
#include "config.h"

const char *LOG_FILE = "/datos.csv";
const char *LOG_FILE_OLD = "/datos_ant.csv";
static String logHeader;
static bool mounted = false;

// Si un firmware nuevo cambió las columnas, el registro viejo no se puede mezclar: se borra.
// (La copia de la PC lo conserva: correr tools/bajar_csv.py antes de actualizar.)
static void dropIfOtherHeader(const char *name) {
  if (!LittleFS.exists(name)) return;
  File f = LittleFS.open(name, "r");
  String first = f ? f.readStringUntil('\n') : String();
  f.close();
  first.trim();
  if (first != logHeader) LittleFS.remove(name);
}

static void writeHeaderIfNew() {
  if (LittleFS.exists(LOG_FILE)) return;
  File f = LittleFS.open(LOG_FILE, "w");
  if (f) { f.println(logHeader); f.close(); }
}

bool logBegin(const char *header) {
  logHeader = header;
  mounted = LittleFS.begin(true);  // true: si la partición no tiene formato, la formatea
  if (mounted) {
    dropIfOtherHeader(LOG_FILE);
    dropIfOtherHeader(LOG_FILE_OLD);
    writeHeaderIfNew();
  }
  return mounted;
}

void logAppend(const String &row) {
  if (!mounted) return;
  File f = LittleFS.open(LOG_FILE, "a");
  if (!f) return;
  f.println(row);
  size_t size = f.size();
  f.close();
  if (size > LOG_MAX_BYTES) {  // rotación: el actual pasa a ser el anterior
    LittleFS.remove(LOG_FILE_OLD);
    LittleFS.rename(LOG_FILE, LOG_FILE_OLD);
    writeHeaderIfNew();
  }
}

size_t logBytes() {
  if (!mounted) return 0;
  size_t total = 0;
  for (const char *name : {LOG_FILE_OLD, LOG_FILE}) {
    File f = LittleFS.open(name, "r");
    if (f) { total += f.size(); f.close(); }
  }
  return total;
}
