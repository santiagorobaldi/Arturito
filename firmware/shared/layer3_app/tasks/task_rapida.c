#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"
#include "driver_encoder.h"
#include "bloque_cinematica.h"
#include "bloque_traccion.h"
#include "sistema_base.h"
#include "hal_time.h"

#define PERIODO_RAPIDA_MS     10
#define DT_MAX_S              (5.0f * DT_RAPIDA_S)   /* dt mayor => se descarta la muestra */

#define FAULT_LIMIT           5      /* lecturas fallidas consecutivas => error */
#define DIVISOR_LOG_POSE      30     /* 30 x 10 ms = 300 ms */

/* Referencia de velocidad TEMPORAL, igual para ambas ruedas [rad/s].
 * Se aplica mientras el modo esta en RUN; en STOP la referencia es 0.
 * 3 rad/s con rueda de 2.2 cm de radio = ~6.6 cm/s. Probar con las ruedas
 * en el aire. Reemplazar cuando exista la cola de referencias de Media. */
#define VEL_REF_PRUEBA_RADS   3.0f

/* Signo de cada encoder: debe dar POSITIVO cuando la rueda avanza.
 * Verificar girando cada rueda a mano hacia adelante. */
#define ENC_IZQ_SIGNO         (1.0f)
#define ENC_DER_SIGNO         (1.0f)

#define PI_F                  3.14159265359f

static float wrap_pi(float a)
{
    if (a >   PI_F) a -= 2.0f * PI_F;
    else if (a <= -PI_F) a += 2.0f * PI_F;
    return a;
}

void taskRapida(void *pvParameters)
{
    (void)pvParameters;

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_RAPIDA_MS);

    uint32_t notif_bits = 0;
    bool modo_activo = false;

    Velocidad_ruedas vel_ref = {0.0f, 0.0f};   /* rad/s */
    Velocidad_ruedas vel_act = {0.0f, 0.0f};   /* rad/s, medida */
    Posicion pose = {0.0f, 0.0f, 0.0f};        /* x,y [cm], theta [rad] */

    /* Estado de la medicion de velocidad */
    float anterior_izq = 0.0f, anterior_der = 0.0f;
    uint32_t t_ant = 0;
    bool listo = false;            /* ya hay una muestra anterior valida */

    uint8_t fallos_enc = 0;
    bool error_reportado = false;
    uint8_t contador_log = 0;
    char linea[SUP_MSG_MAX_LEN];

    traccion_init();
    traccion_frenar();             /* motores frenados al arrancar */

    for (;;)
    {
        
        if (xTaskNotifyWait(0x00, 0xFFFFFFFFUL, &notif_bits, 0) == pdTRUE) {
            if (notif_bits & CMD_MODO_STOP) {
                modo_activo = false;
                vel_ref = (Velocidad_ruedas){0.0f, 0.0f};
                traccion_frenar();
            }
            if (notif_bits & CMD_MODO_RUN) {
                traccion_control_reset();      /* limpia integradores */
                vel_ref = (Velocidad_ruedas){VEL_REF_PRUEBA_RADS, VEL_REF_PRUEBA_RADS};
                modo_activo = true;
            }
        }

        
        float enc_izq = 0.0f, enc_der = 0.0f;
        const bool enc_ok = encoder_get_angle_rad(ENC_IZQ, &enc_izq) == ENCODER_OK &&
                            encoder_get_angle_rad(ENC_DER, &enc_der) == ENCODER_OK;
        const uint32_t t_now = hal_time_us();

        if (enc_ok) {
            fallos_enc = 0;
            error_reportado = false;
        } 
        /*else {
            if (fallos_enc < FAULT_LIMIT) fallos_enc++;
            if (fallos_enc >= FAULT_LIMIT && !error_reportado) {
                error_reportado = true;                   
                supervisora_reportar_error(ERR_ENCODER);
            }
        }
        */

        /
        if (enc_ok) {
            if (listo) {
                const float dt = (float)(t_now - t_ant) * 1e-6f;    /* s */

                if (dt > 0.0f && dt <= DT_MAX_S) {
                    
                    const float d_izq = ENC_IZQ_SIGNO * wrap_pi(enc_izq - anterior_izq);
                    const float d_der = ENC_DER_SIGNO * wrap_pi(enc_der - anterior_der);

                    
                    vel_act.w_izq = d_izq / dt;
                    vel_act.w_der = d_der / dt;

                    
                    const VelocidadesRuedas giros = { .w_der = d_der, .w_izq = d_izq };
                    const VelocidadesChasis inc = cinematica_directa(giros);

                    const Posicion local = {
                        .x = inc.v,
                        .y = 0.0f,
                        .theta = pose.theta + inc.w
                    };
                    const Posicion d = transformar_a_marco_global(local);
                    pose.x += d.x;
                    pose.y += d.y;
                    pose.theta = wrap_pi(pose.theta + inc.w);
                }
            }
            anterior_izq = enc_izq;     /* siempre se resincroniza, tambien */
            anterior_der = enc_der;     /* tras descartar una muestra       */
            t_ant = t_now;
            listo = true;
        }

        /* TODO: publicar la pose a Media cuando exista su cola:
         *       xQueueOverwrite(q_pose, &pose); */

        
        if (modo_activo && enc_ok) {
            traccion_control_update(vel_act, vel_ref, dt);
        } else {
            traccion_frenar();
        }

        /* Log de pose y velocidades via supervisora */
        if (++contador_log >= DIVISOR_LOG_POSE) {
            contador_log = 0;
            snprintf(linea, sizeof(linea),
                     "POSE x=%.1f y=%.1f th=%.2f wi=%.1f wd=%.1f r=%.1f",
                     (double)pose.x, (double)pose.y, (double)pose.theta,
                     (double)vel_act.w_izq, (double)vel_act.w_der,
                     (double)vel_ref.w_izq);
            supervisora_log(linea);
        }

        vTaskDelayUntil(&xLastWakeTime, xPeriodo);
    }
}
