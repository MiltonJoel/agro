# Nodo agro ESP32

Nodo agro de precisión con un kit ESP32 (NodeMCU-32S):

- **Módulo A, monitoreo:** humedad de suelo, temperatura y humedad del aire, una segunda temperatura y luz.
- **Módulo B, pulverización selectiva:** demo que separa planta de suelo con el índice de exceso de verde (ExG) y mueve una boquilla.

Página del proyecto: <https://nodoagro.vercel.app> (código en el repo `nodo-agro-esp32`).

## Estado

| Parte | Estado |
|---|---|
| Módulo A, Fase 1: lectura de sensores, filtros, calibración, CSV por serie | Hecho |
| Registro en la PC y gráfico (`tools/`) | Hecho |
| Módulo A: LittleFS, semáforo y LCD, Wi-Fi y Telegram, deep sleep | Planeado |
| Módulo B: sensor de color ExG + servo | Planeado (hoy es un parpadeo de prueba) |

Todo lo que dice "Planeado" se describe en la página, pero todavía no está en este firmware.

## Estructura

```
firmware/monitor/   Módulo A (main.cpp y config.h con pines y sensores)
firmware/spray/     Módulo B (por ahora, parpadeo de prueba)
lib/common/src/     Código compartido: filters.h (media recortada, EMA), soil.h (calibración)
include/            secrets.example.h (secrets.h no se versiona)
tools/              log_serial.py (guarda el CSV) y plot_fase1.py (gráfico)
tests/              Tests que corren en la PC, sin la placa
data/               CSV de mediciones
docs/               Diagramas y fotos
```

## Hardware del módulo A (Fase 1)

Placa: NodeMCU-32S. Los pines están en `firmware/monitor/config.h`; en algunas placas la serigrafía dice `P34` en vez de `GPIO34`, es el mismo pin.

| Componente | Conexión | Notas |
|---|---|---|
| Sensor de suelo resistivo (el de nivel de agua del kit) | VCC a **GPIO25**, señal a **GPIO34**, GND a GND | GPIO25 lo energiza solo mientras mide, para frenar la corrosión |
| DHT11 | Datos a **GPIO4**, VCC a 3V3, GND | Si es el sensor suelto (sin módulo), poné 10 kΩ entre datos y 3V3 |
| LM35DZ | Vs a **VIN (5 V)**, salida a **GPIO36 (VP)**, GND | Necesita más de 4 V de alimentación; la salida no pasa de 1 V |
| Fotoresistencia + 10 kΩ | LDR entre 3V3 y **GPIO39 (VN)**, 10 kΩ entre GPIO39 y GND | Más luz, más milivoltios |
| Pulsador | Entre **GPIO23** y GND | Usa el pull-up interno |
| LED azul integrado | GPIO2 | Parpadea en cada lectura |

Todas las entradas analógicas están en el ADC1, que sigue funcionando con el Wi-Fi prendido. Cada sensor se habilita en `config.h` (`USE_SOIL`, `USE_DHT`, `USE_LM35`, `USE_LDR`); uno en 0 aparece vacío en el CSV.

## Cómo compilar y flashear

Necesitás [PlatformIO](https://platformio.org/install) (la extensión de VS Code o la línea de comandos). La primera compilación baja la plataforma `espressif32` 6.13.0 (core de Arduino 2.0.17) y las librerías del DHT.

```bash
cp include/secrets.example.h include/secrets.h   # completá tus datos (no se sube a GitHub)
pio run -e monitor -t upload -t monitor          # módulo A: compila, flashea y abre el monitor
pio run -e spray   -t upload -t monitor          # módulo B
```

También hay atajos: `make build`, `make upload-monitor`, `make upload-spray`, `make monitor`.

En Linux, si no podés abrir `/dev/ttyUSB0`, sumá tu usuario al grupo `dialout` y volvé a iniciar sesión. Si el upload no arranca, mantené apretado el botón BOOT de la placa hasta que empiece a escribir.

## Uso del módulo A

Al arrancar imprime mensajes que empiezan con `#` y, a los 2 segundos, una fila de CSV cada 10 s (115200 baudios):

```
ms,soil_mv,soil_ema_mv,soil_pct,t_dht_c,hr_dht,t_lm35_c,luz_mv,luz_pct
```

- **Suelo:** se energiza 50 ms antes de medir, se toman 16 muestras, se descartan las 3 más altas y las 3 más bajas, y se suaviza con una media exponencial (α = 0,2).
- `soil_pct` queda vacío hasta que calibres.

**Calibración de dos puntos**, con el pulsador o con la tecla `c` en el monitor serie:

1. Clavá el sensor en tierra seca y apretá el botón.
2. Regá (o usá tierra recién regada) y apretá otra vez.

Se guarda en la flash y sobrevive a los reinicios. Si seco y mojado quedan a menos de 200 mV, se descarta y vuelve la calibración anterior.

| Tecla | Qué hace |
|---|---|
| `c` | Empieza o avanza la calibración (igual que el botón) |
| `q` | Cancela una calibración a medias |
| `p` | Muestra la calibración guardada |
| `b` | Borra la calibración |
| `h` | Vuelve a imprimir el encabezado del CSV |

## Registrar y graficar en la PC

```bash
~/.platformio/penv/bin/python tools/log_serial.py              # /dev/ttyUSB0
~/.platformio/penv/bin/python tools/log_serial.py COM3          # Windows
pip install -r requirements-tools.txt                           # solo para graficar
python3 tools/plot_fase1.py data/fase1_AAAAMMDD_HHMM.csv        # guarda el PNG al lado
```

`log_serial.py` agrega la hora de la PC como primera columna y no resetea la placa al abrir el puerto. Cerrá `pio device monitor` antes, porque el puerto es uno solo.

## Tests

Corren en la PC, sin la placa ni PlatformIO (hace falta `g++` y Python 3):

```bash
make test
```

- `tests/host/test_filters.cpp`: media recortada, EMA y calibración del suelo.
- `tests/test_log_serial.py`: qué guarda el registrador y que su encabezado coincida con el del firmware.

GitHub Actions (`.github/workflows/ci.yml`) corre los tests y compila los dos módulos en cada push.

## Credenciales

`include/secrets.h` (copia de `secrets.example.h`) guarda la red Wi-Fi y el bot de Telegram. Está en `.gitignore`: nunca lo subas. La Fase 1 no lo usa todavía.

## Problemas comunes

| Síntoma | Qué revisar |
|---|---|
| `t_dht_c` y `hr_dht` vacíos | Cable de datos en GPIO4, alimentación a 3V3, pull-up si es el sensor suelto |
| `soil_pct` vacío | Falta calibrar (`p` lo confirma) |
| `CAL ERROR` al calibrar | El sensor no está en la tierra o el cable de GPIO25 está suelto |
| El LM35 marca cerca de 0 °C | Vs tiene que ir a VIN (5 V), no a 3V3 |
| `log_serial.py` no guarda filas | Que no esté abierto otro monitor serie y que el puerto sea el correcto |
