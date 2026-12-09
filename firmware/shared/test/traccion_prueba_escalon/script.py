"""Conectarse a Arturito, enviar comandos y guardar ensayos CSV automaticamente."""

from datetime import datetime
from pathlib import Path
import socket
import threading

HOST = "192.168.4.1"
PORT = 3333
CARPETA_SALIDA = Path("ensayos_csv")


def limpiar_prefijo(linea: str, marcador: str) -> str:
    """Elimina cualquier prefijo que agregue supervisora_log antes del texto."""
    idx = linea.find(marcador)
    return linea[idx:] if idx != -1 else linea


def recibir(conexion: socket.socket) -> None:
    CARPETA_SALIDA.mkdir(parents=True, exist_ok=True)
    capturando = False
    archivo_csv = None
    ruta_actual = None
    filas_guardadas = 0

    try:
        with conexion.makefile("r", encoding="utf-8", errors="replace") as stream:
            for raw in stream:
                linea = raw.rstrip("\r\n")

                if "CSV_START" in linea:
                    if archivo_csv is not None:
                        archivo_csv.close()
                    timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
                    ruta_actual = CARPETA_SALIDA / f"escalon_{timestamp}.csv"
                    archivo_csv = open(ruta_actual, "w", encoding="utf-8", newline="")
                    capturando = True
                    filas_guardadas = 0
                    print(f"\n[CSV] Recibiendo datos -> {ruta_actual}...", flush=True)
                    continue

                if "CSV_END" in linea and capturando:
                    if archivo_csv is not None:
                        archivo_csv.flush()
                        archivo_csv.close()
                        archivo_csv = None
                    capturando = False
                    # Resta 1 por la fila de encabezado
                    muestras = max(0, filas_guardadas - 1)
                    print(
                        f"\n[CSV] Guardado completo ({muestras} muestras) en {ruta_actual}\n> ",
                        end="",
                        flush=True,
                    )
                    continue

                if capturando and archivo_csv is not None:
                    # Si supervisora_log antepone algo (ej: "[SUP] "), lo recorta
                    if "t_us," in linea:
                        linea_limpia = limpiar_prefijo(linea, "t_us,")
                    else:
                        # Busca el primer digito de t_us
                        primer_digito = next(
                            (i for i, c in enumerate(linea) if c.isdigit()), 0
                        )
                        linea_limpia = linea[primer_digito:]

                    archivo_csv.write(linea_limpia + "\n")
                    filas_guardadas += 1
                else:
                    print("\n" + linea, flush=True)
    finally:
        if archivo_csv is not None:
            archivo_csv.close()


def main() -> None:
    try:
        print(f"Conectando a {HOST}:{PORT}...", flush=True)
        with socket.create_connection((HOST, PORT), timeout=10) as conexion:
            print("Conectado. Escribi el comando de inicio (ej: RUN) y Enter.", flush=True)
            conexion.settimeout(None)
            threading.Thread(target=recibir, args=(conexion,), daemon=True).start()

            while True:
                comando = input("> ").strip()
                if comando:
                    conexion.sendall((comando + "\n").encode("utf-8"))
    except (KeyboardInterrupt, EOFError):
        print("\nSaliendo...")
    except OSError as error:
        print(f"No se pudo comunicar con el ESP32: {error}")


if __name__ == "__main__":
    main()