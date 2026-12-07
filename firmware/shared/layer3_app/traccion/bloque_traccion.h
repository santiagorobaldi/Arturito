#ifndef BLOQUE_TRACCION_H
#define BLOQUE_TRACCION_H

typedef struct
{
    float w_izq;
    float w_der;
} Velocidad_ruedas;

void traccion_init();

void traccion_control_update(Velocidad_ruedas velocidad_actual, Velocidad_ruedas velocidad_referencia, float dt);

void traccion_control_reset();

void traccion_frenar();

#endif