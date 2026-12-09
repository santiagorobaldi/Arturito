#ifndef BLOQUE_TRACCION_H
#define BLOQUE_TRACCION_H

#include <stdbool.h>

typedef struct
{
    float w_izq;
    float w_der;
} Velocidad_ruedas;

typedef struct
{
    float pwm_izq;
    float pwm_der;
} PWM_ruedas;

bool traccion_init(void);

void traccion_control_update(Velocidad_ruedas velocidad_actual, Velocidad_ruedas velocidad_referencia, float dt);

void traccion_control_reset();

void traccion_frenar();

PWM_ruedas traccion_get_ultimo_pwm(void);

#endif
