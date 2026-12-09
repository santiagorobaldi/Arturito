#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "task_rapida.h"
#include "FreeRTOS.h"
#include "task.h"
#include "driver_encoder.h"
#include "bloque_cinematica.h"
#include "bloque_traccion.h"
#include "sistema_base.h"
#include "hal_time.h"
#include "pose.h"

#define PERIODO_RAPIDA_MS 10
#define DT_MAX_S (5.0f * PERIODO_RAPIDA_MS / 1000.0f)

#define FAULT_LIMIT 5       /* lecturas fallidas consecutivas => error */
#define DIVISOR_LOG_POSE 30 /* 30 x 10 ms = 300 ms */

/* Constante de tiempo del filtro pasa-bajos IIR para velocidad [s] */
#define TAU_FILTRO_VEL_S 0.020f /* 20 ms: suaviza ruido sin atrasar el PI */

/* Parametros del ensayo por distancia */
#define VEL_REF_PRUEBA_RADS 7.0f
#define DISTANCIA_OBJETIVO_CM 100.0f /* Corte al recorrer 100 cm */

/* Signo de cada encoder: debe dar POSITIVO cuando la rueda avanza. */
#define ENC_IZQ_SIGNO (1.0f)
#define ENC_DER_SIGNO (-1.0f)

#define PI_F 3.14159265359f

/* =========================================================================
 * MODULO TEMPORAL DE LOG DUAL VELOCIDAD + PWM (poner en 0 al terminar)
 * ========================================================================= */
#define HABILITAR_LOG_ESCALON 1

#if HABILITAR_LOG_ESCALON

/* 800 x 12 bytes = 9.6 KB en .bss (entra en RamLoc32 y cubre 8.0 s) */
#define LOG_MAX_MUESTRAS 800
#define TICKS_PAUSA_ENTRE_CSV 110 /* 1.1 s para cambiar timestamp HHMMSS */

typedef enum
{
    LOG_INACTIVO = 0,
    LOG_CAPTURANDO,
    LOG_VOLCANDO_VEL,
    LOG_PAUSA_ENTRE_CSV,
    LOG_VOLCANDO_PWM
} log_estado_t;

typedef struct
{
    uint32_t t_us;
    int16_t w_izq_mrad;
    int16_t w_der_mrad;
    int16_t pwm_izq_c; /* centesimas de %PWM (100.00% -> 10000) */
    int16_t pwm_der_c;
} LogMuestra;

static LogMuestra log_buffer[LOG_MAX_MUESTRAS];
static log_estado_t log_estado = LOG_INACTIVO;
static uint32_t log_t_inicio_us = 0;
static float log_ref_guardada = 0.0f;
static uint16_t log_idx = 0;
static uint16_t log_total = 0;
static uint16_t log_paso_volcado = 0;

static int16_t escalar_i16(float valor, float factor)
{
    float esc = valor * factor;
    if (esc > 32000.0f)
        esc = 32000.0f;
    else if (esc < -32000.0f)
        esc = -32000.0f;
    return (int16_t)esc;
}

static void log_escalon_iniciar(float ref_inicial)
{
    if (log_estado != LOG_INACTIVO)
        return;

    log_t_inicio_us = hal_time_us();
    log_ref_guardada = ref_inicial;
    log_buffer[0] = (LogMuestra){
        .t_us = 0,
        .w_izq_mrad = 0,
        .w_der_mrad = 0,
        .pwm_izq_c = 0,
        .pwm_der_c = 0};
    log_idx = 1;
    log_total = 0;
    log_estado = LOG_CAPTURANDO;
}

static void log_escalon_finalizar_y_volcar(void)
{
    if (log_estado != LOG_CAPTURANDO)
        return;

    if (log_idx > 1)
    {
        log_total = log_idx;
        log_paso_volcado = 0;
        log_estado = LOG_VOLCANDO_VEL;
    }
    else
    {
        log_estado = LOG_INACTIVO;
    }
}

static bool log_escalon_volcando(void)
{
    return (log_estado == LOG_VOLCANDO_VEL) ||
           (log_estado == LOG_PAUSA_ENTRE_CSV) ||
           (log_estado == LOG_VOLCANDO_PWM);
}

/* Guarda (w, pwm) en RAM o vuelca los 2 CSVs secuencialmente */
static void log_escalon_actualizar(uint32_t t_now, Velocidad_ruedas ref,
                                   Velocidad_ruedas act, PWM_ruedas pwm,
                                   bool vel_valida)
{
    (void)ref;

    if (log_estado == LOG_CAPTURANDO)
    {
        if (vel_valida && log_idx < LOG_MAX_MUESTRAS)
        {
            log_buffer[log_idx++] = (LogMuestra){
                .t_us = t_now - log_t_inicio_us,
                .w_izq_mrad = escalar_i16(act.w_izq, 1000.0f),
                .w_der_mrad = escalar_i16(act.w_der, 1000.0f),
                .pwm_izq_c = escalar_i16(pwm.pwm_izq, 100.0f),
                .pwm_der_c = escalar_i16(pwm.pwm_der, 100.0f)};
        }
    }
    else if (log_estado == LOG_VOLCANDO_VEL)
    {
        char linea_csv[SUP_MSG_MAX_LEN];

        if (log_paso_volcado == 0)
        {
            if (supervisora_log("CSV_START"))
                log_paso_volcado++;
        }
        else if (log_paso_volcado == 1)
        {
            if (supervisora_log("t_us,w_ref,w_izq,w_der"))
                log_paso_volcado++;
        }
        else if (log_paso_volcado < (uint16_t)(2 + log_total))
        {
            const LogMuestra *m = &log_buffer[log_paso_volcado - 2];
            snprintf(linea_csv, sizeof(linea_csv), "%lu,%.2f,%.4f,%.4f",
                     (unsigned long)m->t_us,
                     (double)log_ref_guardada,
                     (double)m->w_izq_mrad * 0.001,
                     (double)m->w_der_mrad * 0.001);
            if (supervisora_log(linea_csv))
                log_paso_volcado++;
        }
        else
        {
            if (supervisora_log("CSV_END"))
            {
                log_paso_volcado = 0;
                log_estado = LOG_PAUSA_ENTRE_CSV;
            }
        }
    }
    else if (log_estado == LOG_PAUSA_ENTRE_CSV)
    {
        if (++log_paso_volcado >= TICKS_PAUSA_ENTRE_CSV)
        {
            log_paso_volcado = 0;
            log_estado = LOG_VOLCANDO_PWM;
        }
    }
    else if (log_estado == LOG_VOLCANDO_PWM)
    {
        char linea_csv[SUP_MSG_MAX_LEN];

        if (log_paso_volcado == 0)
        {
            if (supervisora_log("CSV_START"))
                log_paso_volcado++;
        }
        else if (log_paso_volcado == 1)
        {
            if (supervisora_log("t_us,pwm_izq,pwm_der"))
                log_paso_volcado++;
        }
        else if (log_paso_volcado < (uint16_t)(2 + log_total))
        {
            const LogMuestra *m = &log_buffer[log_paso_volcado - 2];
            snprintf(linea_csv, sizeof(linea_csv), "%lu,%.2f,%.2f",
                     (unsigned long)m->t_us,
                     (double)m->pwm_izq_c * 0.01,
                     (double)m->pwm_der_c * 0.01);
            if (supervisora_log(linea_csv))
                log_paso_volcado++;
        }
        else
        {
            if (supervisora_log("CSV_END"))
                log_estado = LOG_INACTIVO;
        }
    }
}

#else
/* Stubs vacios cuando HABILITAR_LOG_ESCALON == 0 */
#define log_escalon_iniciar(ref) ((void)(ref))
#define log_escalon_finalizar_y_volcar() ((void)0)
#define log_escalon_volcando() (false)
#define log_escalon_actualizar(t, r, a, p, v) ((void)(t), (void)(r), (void)(a), (void)(p), (void)(v))
#endif
/* ========================================================================= */

static float wrap_pi(float a)
{
    if (a > PI_F)
        a -= 2.0f * PI_F;
    else if (a <= -PI_F)
        a += 2.0f * PI_F;
    return a;
}

void taskPIDEscalon(void *pvParameters)
{
    (void)pvParameters;

    TickType_t xLastWakeTime = xTaskGetTickCount();
    const TickType_t xPeriodo = pdMS_TO_TICKS(PERIODO_RAPIDA_MS);

    uint32_t notif_bits = 0;
    bool modo_activo = false;

    Velocidad_ruedas vel_ref = {0.0f, 0.0f};      /* rad/s */
    Velocidad_ruedas vel_act = {0.0f, 0.0f};      /* rad/s, filtrada */
    Velocidad_ruedas vel_filtrada = {0.0f, 0.0f}; /* estado del filtro IIR */
    Posicion pose = {0.0f, 0.0f, 0.0f};           /* x,y [cm], theta [rad] */

    /* Estado de la medicion de velocidad */
    float anterior_izq = 0.0f, anterior_der = 0.0f;
    uint32_t t_ant = 0;
    bool listo = false; /* ya hay una muestra anterior valida */

    uint8_t fallos_enc = 0;
    uint8_t contador_log = 0;
    char linea[SUP_MSG_MAX_LEN];

    for (;;)
    {
        if (xTaskNotifyWait(0x00, 0xFFFFFFFFUL, &notif_bits, 0) == pdTRUE)
        {
            if (notif_bits & (CMD_MODO_STOP | CMD_SHUTDOWN))
            {
                modo_activo = false;
                vel_ref = (Velocidad_ruedas){0.0f, 0.0f};
                vel_filtrada = (Velocidad_ruedas){0.0f, 0.0f};
                traccion_frenar();
                log_escalon_finalizar_y_volcar(); /* HOOK 1 */
            }
            else if ((notif_bits & CMD_MODO_RUN) && fallos_enc < FAULT_LIMIT)
            {
                traccion_control_reset(); /* limpia integradores */
                vel_filtrada = (Velocidad_ruedas){0.0f, 0.0f};
                pose = (Posicion){0.0f, 0.0f, 0.0f}; /* reinicia origen para medir 100 cm */
                vel_ref = (Velocidad_ruedas){VEL_REF_PRUEBA_RADS, VEL_REF_PRUEBA_RADS};
                modo_activo = true;
                log_escalon_iniciar(VEL_REF_PRUEBA_RADS); /* HOOK 2 */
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
                modo_activo = false;
                vel_ref = (Velocidad_ruedas){0};
                vel_filtrada = (Velocidad_ruedas){0};
                supervisora_reportar_error(ERR_ENCODER);
                log_escalon_finalizar_y_volcar(); /* HOOK 3 */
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

                    /* 1. Velocidad cruda -> filtro pasa-bajos IIR -> entra al PI y al log */
                    const float w_izq_cruda = d_izq / dt;
                    const float w_der_cruda = d_der / dt;
                    const float alpha = dt / (TAU_FILTRO_VEL_S + dt);

                    vel_filtrada.w_izq += alpha * (w_izq_cruda - vel_filtrada.w_izq);
                    vel_filtrada.w_der += alpha * (w_der_cruda - vel_filtrada.w_der);

                    vel_act = vel_filtrada;
                    velocidad_valida = true;

                    /* 2. Odometria usa los incrementos crudos d_izq y d_der (sin retardo) */
                    const VelocidadesRuedas giros = {.w_der = d_der, .w_izq = d_izq};
                    const VelocidadesChasis inc = cinematica_directa(giros);

                    const Posicion local = {
                        .x = inc.v,
                        .y = 0.0f,
                        .theta = pose.theta + inc.w};
                    const Posicion d = transformar_a_marco_global(local);
                    pose_actualizar(&pose, d.x, d.y, inc.w);
                    pose.theta = wrap_pi(pose.theta);
                }
            }
            anterior_izq = enc_izq;
            anterior_der = enc_der;
            t_ant = t_now;
            listo = true;
        }

        /* Unico corte normal: al alcanzar 100 cm desde el punto de arranque */
        const float dist_sq = pose.x * pose.x + pose.y * pose.y;
        if (modo_activo && dist_sq >= (DISTANCIA_OBJETIVO_CM * DISTANCIA_OBJETIVO_CM))
        {
            modo_activo = false;
            vel_ref = (Velocidad_ruedas){0.0f, 0.0f};
            vel_filtrada = (Velocidad_ruedas){0.0f, 0.0f};
            traccion_frenar();

            snprintf(linea, sizeof(linea),
                     "POSE x=%.1f y=%.1f th=%.2f wi=%.1f wd=%.1f r=%.1f",
                     (double)pose.x, (double)pose.y, (double)pose.theta,
                     (double)vel_act.w_izq, (double)vel_act.w_der,
                     (double)vel_ref.w_izq);
            supervisora_log(linea);

            log_escalon_finalizar_y_volcar(); /* HOOK 4 */
        }

        if (modo_activo && velocidad_valida)
        {
            traccion_control_update(vel_act, vel_ref, dt);
        }
        else
        {
            traccion_frenar();
        }

        if (!velocidad_valida)
        {
            vel_act = (Velocidad_ruedas){0};
            vel_filtrada = (Velocidad_ruedas){0};
        }

        /* HOOK 5: registra (w, pwm) o vuelca ambos CSVs */
        log_escalon_actualizar(t_now, vel_ref, vel_act,
                               traccion_get_ultimo_pwm(), velocidad_valida);

        /* Log de pose y velocidades via supervisora (pausado durante volcado CSV) */
        if (!log_escalon_volcando() && ++contador_log >= DIVISOR_LOG_POSE)
        {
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