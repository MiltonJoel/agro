#!/usr/bin/env python3
"""Baja por Wi-Fi el registro del nodo y lo suma a data/nodo_agro.csv, sin repetir filas.

La placa solo guarda los últimos 4 a 8 días; este archivo de la PC los acumula todos.
Se puede correr a mano cuando quieras, o solo con un timer (ver README). Solo usa la
biblioteca estándar de Python.
    python3 tools/bajar_csv.py                            # http://nodo-agro.local
    python3 tools/bajar_csv.py http://192.168.100.25      # por IP
"""
import os
import pathlib
import sys
import time
import urllib.request

URL = "http://nodo-agro.local"
OUT = pathlib.Path(__file__).resolve().parent.parent / "data" / "nodo_agro.csv"


def merge(saved, downloaded):
    """Devuelve (líneas unidas, cantidad de filas nuevas). La primera línea es el encabezado."""
    header, rows = downloaded[0], downloaded[1:]
    if not header.startswith("ms,"):
        raise ValueError("la respuesta no es el CSV del nodo")
    seen, columns = set(saved), header.count(",")
    new = []
    for row in rows:
        # Se saltean las repetidas y las cortadas (por ejemplo, un corte de luz al escribir).
        if row.count(",") == columns and row not in seen:
            seen.add(row)
            new.append(row)
    return (saved or [header]) + new, len(new)


def download(url, tries=3):
    for i in range(tries):
        try:
            with urllib.request.urlopen(url + "/datos.csv", timeout=30) as r:
                return r.read().decode("utf-8", "replace").splitlines()
        except OSError as e:
            if i == tries - 1:
                raise SystemExit(f"No pude bajar {url}/datos.csv: {e}")
            time.sleep(20)


def main(argv):
    url = argv[1].rstrip("/") if len(argv) > 1 else URL
    lines = download(url)
    if not lines:
        raise SystemExit("El nodo respondió vacío; no se cambió nada.")
    saved = OUT.read_text(encoding="utf-8").splitlines() if OUT.exists() else []
    if saved and lines[0].startswith("ms,") and saved[0] != lines[0]:
        # Un firmware nuevo cambió las columnas: el archivo viejo se conserva con la fecha.
        old = OUT.with_name(f"nodo_agro_hasta_{time.strftime('%Y%m%d_%H%M%S')}.csv")
        os.replace(OUT, old)
        print(f"Cambiaron las columnas: lo anterior quedó en {old}")
        saved = []
    try:
        merged, added = merge(saved, lines)
    except ValueError as e:
        raise SystemExit(f"No se cambió nada: {e}")
    tmp = OUT.with_suffix(".tmp")  # se escribe aparte y se reemplaza, así nunca queda a medias
    tmp.write_text("\n".join(merged) + "\n", encoding="utf-8")
    os.replace(tmp, OUT)
    print(f"{added} filas nuevas, {len(merged) - 1} en total en {OUT}")


if __name__ == "__main__":
    main(sys.argv)
