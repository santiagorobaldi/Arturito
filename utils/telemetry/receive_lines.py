"""Conectarse a Arturito, recibir lineas y enviar comandos desde la consola."""

import socket
import threading


def recibir(conexion):
    with conexion.makefile("r", encoding="utf-8", errors="replace") as stream:
        for linea in stream:
            print("\n" + linea.rstrip("\r\n"), flush=True)


try:
    print("Conectando a 192.168.4.1:3333...", flush=True)
    with socket.create_connection(("192.168.4.1", 3333), timeout=10) as conexion:
        print("Conectado. Escribi TEST y presiona Enter.", flush=True)
        conexion.settimeout(None)
        threading.Thread(target=recibir, args=(conexion,), daemon=True).start()

        while True:
            comando = input("> ").strip()
            if comando:
                conexion.sendall((comando + "\n").encode("utf-8"))
except (KeyboardInterrupt, EOFError):
    pass
except OSError as error:
    print(f"No se pudo comunicar con el ESP32: {error}")
