# Agro project

Nodo agro de precisión con un kit ESP32: monitoreo agroclimático (módulo A) y demo de pulverización selectiva (módulo B).

## Estructura

```
firmware/monitor/   Módulo A: suelo, T/HR, luz, VPD, alertas
firmware/spray/     Módulo B: sensor de color ExG + servo
lib/common/         Código compartido (filtros, Wi-Fi, Telegram)
include/            secrets.h (no versionado) y secrets.example.h
docs/               Diagramas y fotos
data/               CSV de mediciones
```

## Primeros pasos

```bash
cp include/secrets.example.h include/secrets.h   # completar credenciales
pio run -e monitor -t upload -t monitor          # o -e spray
```

Deberías ver el LED azul parpadeando y `hola desde el modulo monitor` en el monitor serie (115200 baudios).

## Fase 1: sensado del nodo (módulo A)

Sensores habilitados en `firmware/monitor/config.h` (`USE_SOIL_CAP`, `USE_SOIL_RES`, `USE_DHT`, `USE_LM35`, `USE_LDR`). El firmware imprime una fila CSV cada 10 s:

```
ms,soil_mv,soil_ema_mv,soil_pct,t_dht_c,hr_dht,t_lm35_c,luz_mv,luz_pct,vpd_kpa,rocio_c,hora_esp,tmax_hoy,tmin_hoy,gdd_acum
```

- **Suelo:** sensor capacitivo v2.0.0 (TLC555) en GPIO34, alimentado fijo a 3V3. Salida inversa: más seco = más voltaje. 16 muestras, media recortada, EMA α = 0.2. El sensor resistivo (nivel de agua) queda deshabilitado (`USE_SOIL_RES 0`) y reservado para la botella del módulo C.
- **Calibración de dos puntos:** pulsador en GPIO23 (o tecla `c` en el monitor serie): tierra seca → botón → tierra regada → botón. Se guarda en la flash. `p` la muestra, `b` la borra.
- **Registro en la PC:** `~/.platformio/penv/bin/python tools/log_serial.py` guarda `data/fase1_*.csv` con la hora; `python3 tools/plot_fase1.py data/<archivo>.csv` genera el gráfico crudo vs EMA.
- **Indicadores:** VPD, punto de rocío y grados-día (base 10 °C) se calculan en `firmware/monitor/agro.cpp` a partir de la T y HR del DHT11 (celda vacía si el DHT11 no responde).
- **Hora:** por Wi-Fi con NTP (`firmware/monitor/reloj.cpp`, zona UTC-3). Sin red no hay hora y los grados-día no avanzan; el resto sigue midiendo. Tecla `g`: grados-día en cero (el día que se planta).

## Fuentes de las fórmulas

- **VPD (kPa):** presión de saturación con la ecuación de Tetens en la forma de FAO-56, `es = 0.6108 · exp(17.27·T / (T + 237.3))`, y `VPD = es · (1 − HR/100)`. Fuente: Allen, R. G., Pereira, L. S., Raes, D. y Smith, M. (1998). *Crop evapotranspiration: Guidelines for computing crop water requirements*. FAO Irrigation and Drainage Paper 56, ecuación 11. FAO, Roma.
- **Punto de rocío (°C):** fórmula de Magnus con a = 17.27 y b = 237.7 °C: `γ = ln(HR/100) + a·T / (b + T)`, `Td = b·γ / (a − γ)`. Válida aproximadamente entre 0 y 60 °C. Referencia: Lawrence, M. G. (2005). *The relationship between relative humidity and the dewpoint temperature in moist air*. Bulletin of the American Meteorological Society, 86(2), 225–233.
- **Rangos de VPD:** 0,8–1,2 kPa como zona cómoda para cultivos de hoja (valor orientativo de invernadero) y 1,6 kPa como umbral de estrés térmico del proyecto. Son umbrales ajustables, no constantes físicas.
