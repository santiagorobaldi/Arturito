#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"
#include "driver_encoder.h"
#include "driver_drv8833.h"
#include "bloque_traccion.h"
#include "sistema_base.h"
#include "hal_time.h"

#define PERIODO_RAPIDA_MS 10
#define DT_MAX_S (5.0f * PERIODO_RAPIDA_MS / 1000.0f)

#define FAULT_LIMIT 5 /* lecturas fallidas consecutivas => error */

/* Configuracion del ensayo de respuesta al escalon (lazo abierto) */
#define MAX_MUESTRAS 300      /* 300 x 10 ms = 3 segundos de captura */
#define PWM_ESCALON_PCT 50.0f /* Escalon de ciclo de trabajo [%] */

/* Signo de cada encoder: debe dar POSITIVO cuando la rueda avanza */
#define ENC_IZQ_SIGNO (1.0f)
#define ENC_DER_SIGNO (-1.0f)

/* Signo de cada motor (mismo criterio que bloque_traccion.c) */
#define MOTOR_IZQ_SIGNO (-1.0f)
#define MOTOR_DER_SIGNO (-1.0f)

#define PI_F 3.14159265359f

typedef enum
{
    ENSAYO_ESPERA = 0,
    ENSAYO_CAPTURA,
    ENSAYO_VOLCADO
} estado_ensayo_t;

typedef struct
{
    uint32_t t_us;
    float pwm;
    float w_izq;
    float w_der;
} MuestraEscalon;

/* Buffer estatico en RAM (~4.8 KB para 300 muestras) */
static MuestraEscalon buffer_muestras[MAX_MUESTRAS];

static float wrap_pi(float a)
{
    if (a > PI_F)
        a -= 2.0f * PI_F;
    else if (a <= -PI_F)
        a += 2.0f * PI_F;
    return a;
}

void taskTestEscalon(void *pvParameters)
{
    (void)pvParameters;

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_RAPIDA_MS);

    uint32_t notif_bits = 0;
    estado_ensayo_t estado = ENSAYO_ESPERA;

    Velocidad_ruedas vel_act = {0.0f, 0.0f}; /* rad/s, medida */

    /* Estado de la medicion de velocidad */
    float anterior_izq = 0.0f, anterior_der = 0.0f;
    uint32_t t_ant = 0;
    uint32_t t_inicio_us = 0;
    bool listo = false; /* ya hay una muestra anterior valida */

    /* Indices del buffer de ensayo */
    uint16_t idx_muestra = 0;
    uint16_t total_muestras = 0;
    uint16_t paso_volcado = 0; /* 1) DECLARACION */

    uint8_t fallos_enc = 0;
    char linea[SUP_MSG_MAX_LEN];

    for (;;)
    {
        if (xTaskNotifyWait(0x00, 0xFFFFFFFFUL, &notif_bits, 0) == pdTRUE)
        {
            if (notif_bits & (CMD_MODO_STOP | CMD_SHUTDOWN))
            {
                traccion_frenar();
                if (estado == ENSAYO_CAPTURA && idx_muestra > 1)
                {
                    /* Si se frena antes de los 3 s, empieza el volcado desde paso 0 */
                    total_muestras = idx_muestra;
                    paso_volcado = 0; /* 2A) INICIALIZACION (corte manual) */
                    estado = ENSAYO_VOLCADO;
                }
                else
                {
                    estado = ENSAYO_ESPERA;
                }
            }
            else if ((notif_bits & CMD_MODO_RUN) && estado == ENSAYO_ESPERA && fallos_enc < FAULT_LIMIT)
            {
                idx_muestra = 0;
                total_muestras = 0;
                estado = ENSAYO_CAPTURA;
            }
        }

        float enc_izq = 0.0f, enc_der = 0.0f;
        const encoder_status_t izq = encoder_get_angle_rad(ENC_IZQ, &enc_izq);
        const encoder_status_t der = encoder_get_angle_rad(ENC_DER, &enc_der);
        const bool enc_ok = izq == ENCODER_OK && der == ENCODER_OK;
        const uint32_t t_now = hal_time_us();
        float dt = 0.0f;
        bool velocidad_valida = false;

        if (enc_ok)
        {
            fallos_enc = 0;
        }
        else if (fallos_enc < FAULT_LIMIT)
        {
            if (++fallos_enc == FAULT_LIMIT)
            {
                estado = ENSAYO_ESPERA;
                traccion_frenar();
                supervisora_reportar_error(ERR_ENCODER);
            }
        }

        if (enc_ok)
        {
            if (listo)
            {
                dt = (float)(t_now - t_ant) * 1e-6f;

                if (dt > 0.0f && dt <= DT_MAX_S)
                {
                    const float d_izq = ENC_IZQ_SIGNO * wrap_pi(enc_izq - anterior_izq);
                    const float d_der = ENC_DER_SIGNO * wrap_pi(enc_der - anterior_der);

                    vel_act.w_izq = d_izq / dt;
                    vel_act.w_der = d_der / dt;
                    velocidad_valida = true;
                }
            }
            anterior_izq = enc_izq;
            anterior_der = enc_der;
            t_ant = t_now;
            listo = true;
        }

        if (!velocidad_valida)
        {
            vel_act = (Velocidad_ruedas){0.0f, 0.0f};
        }

        switch (estado)
        {
        case ENSAYO_CAPTURA:
            if (idx_muestra == 0)
            {
                t_inicio_us = t_now;
                buffer_muestras[0] = (MuestraEscalon){
                    .t_us = 0,
                    .pwm = PWM_ESCALON_PCT,
                    .w_izq = 0.0f,
                    .w_der = 0.0f};
                idx_muestra = 1;

                drv8833_set_pwm(MOTOR_A, PWM_ESCALON_PCT * MOTOR_IZQ_SIGNO);
                drv8833_set_pwm(MOTOR_B, PWM_ESCALON_PCT * MOTOR_DER_SIGNO);
            }
            else
            {
                if (velocidad_valida && idx_muestra < MAX_MUESTRAS)
                {
                    buffer_muestras[idx_muestra++] = (MuestraEscalon){
                        .t_us = t_now - t_inicio_us,
                        .pwm = PWM_ESCALON_PCT,
                        .w_izq = vel_act.w_izq,
                        .w_der = vel_act.w_der};
                }

                if (idx_muestra >= MAX_MUESTRAS)
                {
                    traccion_frenar();
                    total_muestras = idx_muestra;
                    paso_volcado = 0; /* 2B) INICIALIZACION (fin normal de captura) */
                    estado = ENSAYO_VOLCADO;
                }
                else
                {
                    drv8833_set_pwm(MOTOR_A, PWM_ESCALON_PCT * MOTOR_IZQ_SIGNO);
                    drv8833_set_pwm(MOTOR_B, PWM_ESCALON_PCT * MOTOR_DER_SIGNO);
                }
            }
            break;

        case ENSAYO_VOLCADO:
            traccion_frenar();
            if (paso_volcado == 0)
            {
                if (supervisora_log("CSV_START"))
                    paso_volcado++;
            }
            else if (paso_volcado == 1)
            {
                if (supervisora_log("t_us,pwm,w_izq,w_der"))
                    paso_volcado++;
            }
            else if (paso_volcado < (uint16_t)(2 + total_muestras))
            {
                const MuestraEscalon *m = &buffer_muestras[paso_volcado - 2];
                snprintf(linea, sizeof(linea), "%lu,%.1f,%.4f,%.4f",
                         (unsigned long)m->t_us,
                         (double)m->pwm,
                         (double)m->w_izq,
                         (double)m->w_der);
                if (supervisora_log(linea))
                    paso_volcado++;
            }
            else
            {
                if (supervisora_log("CSV_END"))
                    estado = ENSAYO_ESPERA;
            }
            break;

        case ENSAYO_ESPERA:
        default:
            traccion_frenar();
            break;
        }

        vTaskDelayUntil(&xLastWakeTime, xPeriodo);
    }
}