#ifndef COMUNICACION_H
#define COMUNICACION_H

#include <stdbool.h>

/* Inicializa el enlace externo. */
bool comunicacion_inicializar(void);

/* Envia una linea de texto mediante la HAL de telemetria. */
bool comunicacion_enviar(const char *mensaje);

bool comunicacion_recibir(char *mensaje);

#endif