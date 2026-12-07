#ifndef COMUNICACION_H
#define COMUNICACION_H

#include <stdbool.h>
#include <stddef.h>

bool comunicacion_inicializar(void);
bool comunicacion_enviar(const char *mensaje);
bool comunicacion_recibir(char *mensaje, size_t capacidad);

#endif
