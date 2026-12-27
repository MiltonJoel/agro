#!/usr/bin/env python3
"""Grafica un CSV de la Fase 1: suelo crudo vs filtrado (EMA), temperaturas, humedad y luz.

Necesita pandas y matplotlib:  pip install -r requirements-tools.txt
Uso:
    python3 tools/plot_fase1.py data/fase1_AAAAMMDD_HHMM.csv
    python3 tools/plot_fase1.py data/x.csv --invalido "2026-12-27 11:56,2026-12-27 12:27" \
                                           --evento "2026-12-27 14:28,riego"
--invalido (se puede repetir): tramo con el sensor de suelo fallando. No se borra del CSV:
    en el gráfico se sombrea y esas lecturas de suelo no se dibujan.
--evento (se puede repetir): marca una línea vertical con un texto (por ejemplo, un riego).
Guarda el PNG junto al CSV (sirve para docs/ y el README).
"""
import argparse

import matplotlib.pyplot as plt
import pandas as pd

ap = argparse.ArgumentParser()
ap.add_argument("csv")
ap.add_argument("--invalido", action="append", default=[], metavar="INICIO,FIN")
ap.add_argument("--evento", action="append", default=[], metavar="HORA,TEXTO")
args = ap.parse_args()

df = pd.read_csv(args.csv)
if "hora" not in df:  # CSV bajado de la placa: trae la hora del ESP32 y no la de la PC
    df = df.dropna(subset=["hora_esp"]).rename(columns={"hora_esp": "hora"})
df["hora"] = pd.to_datetime(df["hora"])
if df.empty:
    raise SystemExit(f"{args.csv} no tiene filas de datos todavía.")

invalid = [tuple(pd.Timestamp(x) for x in s.split(",", 1)) for s in args.invalido]
events = [(pd.Timestamp(s.split(",", 1)[0]), s.split(",", 1)[1]) for s in args.evento]
for start, end in invalid:  # el suelo de esos tramos no se dibuja; el resto de los sensores sí
    df.loc[df["hora"].between(start, end), ["soil_mv", "soil_ema_mv", "soil_pct"]] = float("nan")

panels = [("Suelo (mV)", ["soil_mv", "soil_ema_mv"], ["crudo", "EMA"]),
          ("Temperatura (°C)", ["t_dht_c", "t_lm35_c"], ["DHT11", "LM35"]),
          ("HR aire (%)", ["hr_dht"], ["DHT11"]),
          ("VPD (kPa)", ["vpd_kpa"], ["DHT11"]),
          ("Luz (%)", ["luz_pct"], ["fotoresistencia"])]
panels = [p for p in panels if all(c in df for c in p[1]) and df[p[1]].notna().any().any()]
if not panels:
    raise SystemExit(f"{args.csv} no tiene columnas con datos para graficar.")

fig, axes = plt.subplots(len(panels), 1, sharex=True, figsize=(10, 2.6 * len(panels)), squeeze=False)
for i, (ax, (title, cols, labels)) in enumerate(zip(axes[:, 0], panels)):
    for col, label in zip(cols, labels):
        if df[col].notna().any():
            ax.plot(df["hora"], df[col], label=label, lw=1 if col == "soil_mv" else 1.6,
                    alpha=0.5 if col == "soil_mv" else 1)
    for j, (start, end) in enumerate(invalid):
        ax.axvspan(start, end, color="gray", alpha=0.25,
                   label="sensor de suelo con falla" if i == 0 and j == 0 else None)
    for when, text in events:
        ax.axvline(when, color="tab:green", ls="--", lw=1)
        if i == 0:
            ax.annotate(text, (when, 0), xycoords=("data", "axes fraction"),
                        xytext=(4, 6), textcoords="offset points", color="tab:green")
    ax.set_ylabel(title)
    ax.grid(alpha=0.3)
    ax.legend(loc="upper right")
fig.autofmt_xdate()
fig.tight_layout()
out = args.csv.rsplit(".", 1)[0] + ".png"
fig.savefig(out, dpi=150)
print(f"Gráfico guardado en {out}")
