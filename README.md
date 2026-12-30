# Nodo agro ESP32

Nodo agro de precisión con un kit ESP32 (NodeMCU-32S):

- **Módulo A, monitoreo:** humedad de suelo (sensor capacitivo), temperatura y humedad del aire, una segunda temperatura y luz, más VPD, punto de rocío y grados-día.
- **Módulo B, pulverización selectiva:** demo que separa planta de suelo con el índice de exceso de verde (ExG) y mueve una boquilla.

Página del proyecto: <https://nodoagro.vercel.app> (código en el repo `nodo-agro-esp32`).

## Estado

| Parte | Estado |
|---|---|
| Módulo A, Fase 1: lectura de sensores, filtros, calibración, CSV por serie | Hecho |
| Registro en la PC y gráfico (`tools/`) | Hecho |
| Módulo A, Fase 2: VPD, punto de rocío, hora por NTP y grados-día | Hecho |
| Módulo A: registro en la placa, página web y actualización por Wi-Fi | Hecho |
| Módulo A: detección de falla del sensor de suelo | Hecho, probado desconectando el cable |
| Módulo A: aviso de riego en la página ("necesita riego" o no) | Hecho, con límites provisorios hasta calibrar en la maceta |
| Módulo A: buzzer y LCD, Telegram, deep sleep | Planeado |
| Módulo B: sensor de color ExG + servo | Planeado (hoy es un parpadeo de prueba) |

Todo lo que dice "Planeado" se describe en la página, pero todavía no está en este firmware.

## Estructura

```
firmware/monitor/   Módulo A: main.cpp, config.h (pines y sensores), agro.cpp (VPD, rocío, grados-día), reloj.cpp (Wi-Fi y NTP), registro.cpp (CSV en la flash), web.cpp (página y OTA)
firmware/spray/     Módulo B (por ahora, parpadeo de prueba)
lib/common/src/     Código compartido: filters.h (media recortada, EMA), soil.h (calibración y fallas), riego.h (aviso de riego)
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
| Sensor capacitivo de suelo v2.0.0 (TLC555) | VCC a **3V3**, AOUT a **GPIO34**, GND a GND | A 3V3, no a 5 V. Enterrarlo solo hasta la línea blanca. Salida inversa: más seco, más voltaje |
| DHT11 | Datos a **GPIO4**, VCC a 3V3, GND | Si es el sensor suelto (sin módulo), poné 10 kΩ entre datos y 3V3 |
| LM35DZ | Vs a **VIN (5 V)**, salida a **GPIO36 (VP)**, GND | Necesita más de 4 V de alimentación; la salida no pasa de 1 V |
| Fotoresistencia + 10 kΩ | LDR entre 3V3 y **GPIO39 (VN)**, 10 kΩ entre GPIO39 y GND | Más luz, más milivoltios |
| Pulsador | Entre **GPIO23** y GND | Usa el pull-up interno |
| LED azul integrado | GPIO2 | Parpadea en cada lectura |

Todas las entradas analógicas están en el ADC1, que sigue funcionando con el Wi-Fi prendido. Cada sensor se habilita en `config.h` (`USE_SOIL_CAP`, `USE_DHT`, `USE_LM35`, `USE_LDR`); uno en 0 aparece vacío en el CSV. El sensor resistivo (el de nivel de agua del kit) está deshabilitado (`USE_SOIL_RES 0`, señal en GPIO35 y alimentación en GPIO25 si se retoma) y queda reservado para la botella del módulo C.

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
ms,soil_mv,soil_ema_mv,soil_pct,t_dht_c,hr_dht,t_lm35_c,luz_mv,luz_pct,vpd_kpa,rocio_c,hora_esp,tmax_hoy,tmin_hoy,gdd_acum,soil_disp,soil_estado,dht_estado,riego
```

- **Suelo:** se toman 16 muestras, se descartan las 3 más altas y las 3 más bajas, y se suaviza con una media exponencial (α = 0,2).
- **Falla del sensor de suelo:** `soil_estado` dice `OK` o el motivo de la falla. Con falla, `soil_mv` se registra igual, pero `soil_ema_mv` y `soil_pct` quedan vacíos y la página muestra `ERROR_SENSOR`.
  - `E_RANGO`: menos de 700 mV o más de 2780 mV (al aire da unos 2694).
  - `E_RUIDO`: las muestras de una misma lectura difieren demasiado (`soil_disp`, más de 500 mV; lo normal es 50 a 140). Es la que detecta el cable AOUT suelto: en la prueba dio 930 mV de promedio, que parecería tierra mojada, pero 1523 de dispersión.
  - `E_SALTO`: subió más de 400 mV de golpe; la tierra no se seca así. Suele ser el sensor fuera de la tierra.
  - `E_ESPERA`: ya mide bien, pero espera 6 lecturas buenas seguidas antes de volver a confiar.
  - Límite conocido: si la placa arranca con el sensor al aire, no hay lectura anterior para comparar y lo toma como tierra seca.
- **Aviso de riego (`riego`):** en el CSV, `OK`, `PRONTO` (menos de 70 %), `REGAR` (menos de 60 %) o `SIN_DATO` (sensor con falla o sin calibrar). La página lo dice en palabras: "No necesita riego", "Todavía no necesita riego, pero se está secando", "Necesita riego" o "Sin dato". No hay LEDs de semáforo: se sacaron del plan porque la página ya lo dice. Para volver atrás hay que superar el límite por 5 puntos, y para pasar a un estado más seco tiene que sostenerse 10 minutos (al arrancar con tierra seca dice `SIN_DATO` hasta confirmarlo). Decide solo con el capacitivo. **Los límites son provisorios** hasta calibrar en la maceta; están en `config.h` (`RIEGO_*`).
- **VPD y punto de rocío:** con la T y HR del DHT11. `dht_estado` dice si son confiables: `OK`; `SIN_DATO` (no respondió, quedan vacíos); `HR_BAJA` o `HR_ALTA` (HR fuera de 20 a 90 %, lo que mide el DHT11: la T sirve, pero el VPD y el rocío son aproximados y no se deben usar para decidir el riego).
- **Hora:** por Wi-Fi con NTP, en hora argentina (UTC-3). Sin red el nodo sigue midiendo, pero `hora_esp` y los grados-día quedan vacíos hasta que conecte.
- **Grados-día (base 10 °C):** guarda la T máxima y mínima del día y, al cambiar el día, suma `(Tmax + Tmin)/2 − 10` al acumulado, que se guarda en la flash.
- `soil_pct` queda vacío hasta que calibres.

**Calibración de dos puntos**, con el pulsador o con la tecla `c` en el monitor serie:

1. Clavá el sensor en tierra seca y apretá el botón.
2. Regá (o usá tierra recién regada) y apretá otra vez.

Se guarda en la flash y sobrevive a los reinicios. Si seco y mojado quedan a menos de 200 mV, se descarta y vuelve la calibración anterior.

| Tecla | Qué hace |
|---|---|
| `c` | Empieza o avanza la calibración (igual que el botón) |
| `q` | Cancela una calibración a medias |
| `p` | Muestra la calibración guardada y los grados-día |
| `b` | Borra la calibración |
| `g` | Pone los grados-día en cero (el día que se planta) |
| `h` | Vuelve a imprimir el encabezado del CSV |

## Usarlo sin la PC (Wi-Fi)

Con la placa en un cargador USB y conectada a la red de la casa:

- **Página:** `http://nodo-agro.local/` (o la IP que imprime al arrancar) muestra la última lectura y se actualiza cada 10 s. Solo se ve desde la misma red y no pide contraseña.
- **Datos:** `http://nodo-agro.local/datos.csv` baja el registro guardado en la placa, una fila por minuto. Quedan entre los últimos 4 y 8 días; lo más viejo se borra solo. No trae la columna `hora` de la PC: la hora está en `hora_esp`.
- **Copia automática en la PC:** `python3 tools/bajar_csv.py` suma las filas nuevas a `data/nodo_agro.csv`, sin repetir. Para que corra solo, un timer de systemd del usuario (`~/.config/systemd/user/nodo-agro-csv.timer`) lo llama una vez por día. Estado: `systemctl --user list-timers nodo-agro-csv.timer`.
- **Actualizar el firmware:** `pio run -e monitor_ota -t upload`. Pide la contraseña de `OTA_PASSWORD` (en `include/secrets.h`), que también va en `secrets.ini` (copia de `secrets.example.ini`).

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
- `tests/host/test_agro.cpp`: VPD, punto de rocío y grados-día.
- `tests/test_log_serial.py`: qué guarda el registrador y que su encabezado coincida con el del firmware.

GitHub Actions (`.github/workflows/ci.yml`) corre los tests y compila los dos módulos en cada push.

## Credenciales

`include/secrets.h` (copia de `secrets.example.h`) guarda la red Wi-Fi y el bot de Telegram. Está en `.gitignore`: nunca lo subas. El módulo A usa la red Wi-Fi para la hora, la página web y la actualización. `secrets.ini` tampoco se sube.

## Problemas comunes

| Síntoma | Qué revisar |
|---|---|
| `ERROR_SENSOR` que no se va | Cables del capacitivo y que esté clavado. Si lo cambiaste de maceta, reiniciá la placa |
| `t_dht_c` y `hr_dht` vacíos | Cable de datos en GPIO4, alimentación a 3V3, pull-up si es el sensor suelto |
| `soil_pct` vacío | Falta calibrar (`p` lo confirma) |
| `CAL ERROR` al calibrar | El sensor no está en la tierra o el cable de AOUT (GPIO34) está suelto |
| `hora_esp` y `gdd_acum` vacíos | Sin Wi-Fi: revisá la red y la clave en `include/secrets.h` |
| El LM35 marca cerca de 0 °C | Vs tiene que ir a VIN (5 V), no a 3V3 |
| `log_serial.py` no guarda filas | Que no esté abierto otro monitor serie y que el puerto sea el correcto |

## Fuentes de las fórmulas

- **VPD (kPa):** presión de saturación con la ecuación de Tetens en la forma de FAO-56, `es = 0.6108 · exp(17.27·T / (T + 237.3))`, y `VPD = es · (1 − HR/100)`. Fuente: Allen, R. G., Pereira, L. S., Raes, D. y Smith, M. (1998). *Crop evapotranspiration: Guidelines for computing crop water requirements*. FAO Irrigation and Drainage Paper 56, ecuación 11. FAO, Roma.
- **Punto de rocío (°C):** fórmula de Magnus con a = 17.27 y b = 237.7 °C: `γ = ln(HR/100) + a·T / (b + T)`, `Td = b·γ / (a − γ)`. Válida aproximadamente entre 0 y 60 °C. Referencia: Lawrence, M. G. (2005). *The relationship between relative humidity and the dewpoint temperature in moist air*. Bulletin of the American Meteorological Society, 86(2), 225–233.
- **Grados-día:** `GDD = max(0, (Tmax + Tmin)/2 − Tbase)`, con Tbase = 10 °C para albahaca.
- **Rangos de VPD:** 0,8–1,2 kPa como zona cómoda para cultivos de hoja (valor orientativo de invernadero) y 1,6 kPa como umbral de estrés del proyecto. Son umbrales ajustables, no constantes físicas.
