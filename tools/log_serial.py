#!/usr/bin/env python3
"""Guarda el CSV que imprime el ESP32 en data/, agregando la hora de la PC.

Uso (con el python de PlatformIO, que ya trae pyserial):
    ~/.platformio/penv/bin/python tools/log_serial.py              # /dev/ttyUSB0
    ~/.platformio/penv/bin/python tools/log_serial.py /dev/ttyACM0
    ~/.platformio/penv/bin/python tools/log_serial.py COM3          # Windows

Las líneas que empiezan con '#' son mensajes del firmware: se muestran pero no se guardan.
Cortá con Ctrl+C. No dejes abierto `pio device monitor` al mismo tiempo (el puerto es uno solo).

El puerto se abre sin resetear la placa, así que el encabezado que el firmware imprime al
arrancar puede no llegar. Si llega una fila de datos antes que el encabezado, se usa el
encabezado conocido del módulo monitor (DEFAULT_HEADER).
"""
import datetime as dt
import pathlib
import sys

# Tiene que coincidir con printHeader() en firmware/monitor/main.cpp.
DEFAULT_HEADER = ("ms,soil_mv,soil_ema_mv,soil_pct,t_dht_c,hr_dht,t_lm35_c,luz_mv,luz_pct,"
                  "vpd_kpa,rocio_c,hora_esp,tmax_hoy,tmin_hoy,gdd_acum,soil_disp,soil_estado,dht_estado,riego")


class CsvLogger:
    """Decide qué escribir en el archivo por cada línea que llega del puerto serie."""

    def __init__(self, out, default_header=DEFAULT_HEADER, now=dt.datetime.now):
        self.out = out
        self.default_header = default_header
        self.now = now
        self.header = None  # encabezado del firmware, sin la columna "hora"

    def _write_header(self, header):
        self.header = header
        self.out.write("hora," + header + "\n")

    def feed(self, raw):
        """Procesa una línea. Devuelve lo que conviene mostrar en pantalla, o None."""
        line = raw.strip()
        if not line:
            return None
        if line.startswith("#"):
            return line
        if line.startswith("ms,"):
            if self.header is None:
                self._write_header(line)
            elif line != self.header:
                return "# AVISO: el firmware cambió de encabezado; se mantiene el primero"
            return None
        if not line[0].isdigit():
            return None  # basura de arranque o del bootloader
        expected = (self.header or self.default_header).count(",") + 1
        if line.count(",") + 1 != expected:
            return None  # línea cortada (por ejemplo al abrir el puerto a mitad de una fila)
        if self.header is None:
            self._write_header(self.default_header)
        self.out.write(f"{self.now():%Y-%m-%d %H:%M:%S}," + line + "\n")
        return line


def main(argv):
    import serial  # pyserial: viene con PlatformIO

    port = argv[1] if len(argv) > 1 else "/dev/ttyUSB0"
    data_dir = pathlib.Path(__file__).resolve().parent.parent / "data"
    data_dir.mkdir(exist_ok=True)
    out = data_dir / f"fase1_{dt.datetime.now():%Y%m%d_%H%M}.csv"

    ser = serial.Serial()
    ser.port, ser.baudrate, ser.timeout = port, 115200, 15
    ser.dtr = ser.rts = False  # no resetear ni dejar la placa en modo bootloader al abrir
    try:
        ser.open()
    except serial.SerialException as e:
        print(f"No se pudo abrir {port}: {e}", file=sys.stderr)
        print("¿Está conectada la placa? ¿Quedó abierto `pio device monitor`?", file=sys.stderr)
        return 1

    with ser, open(out, "w", buffering=1) as f:
        print(f"Guardando en {out}  (Ctrl+C para terminar)")
        logger = CsvLogger(f)
        try:
            while True:
                shown = logger.feed(ser.readline().decode(errors="replace"))
                if shown:
                    print(shown)
        except KeyboardInterrupt:
            print(f"\nListo: {out}")
        except serial.SerialException as e:
            print(f"\nSe cortó la conexión con la placa ({e}). Lo leído quedó en {out}", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
