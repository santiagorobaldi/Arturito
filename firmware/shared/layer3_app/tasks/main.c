#include "sistema_base.h"
#include "FreeRTOS.h"
#include "driver_encoder.h"
#include "hal_time.h"
#include "task.h"
#include <string.h>
#include <stdio.h>
#include "hal_i2c.h"
#include "driver_drv8833.h"
#include "pose.h"

// Escucha RUN/STOP; si no llega un comando, conserva el modo actual.
static bool escuchar_modo(bool activo, TickType_t espera)
{
    uint32_t comando;
    if (xTaskNotifyWait(0, UINT32_MAX, &comando, espera) == pdTRUE) {
        if (comando & CMD_MODO_STOP) return false;
        if (comando & CMD_MODO_RUN) return true;
    }
    return activo;
}

// Espera un paso de la secuencia, pero permite que STOP lo interrumpa.
static bool esperar_paso_motor(TickType_t duracion)
{
    TickType_t inicio = xTaskGetTickCount();
    TickType_t transcurrido = 0;

    while (transcurrido < duracion) {
        if (!escuchar_modo(true, duracion - transcurrido)) return false;
        transcurrido = xTaskGetTickCount() - inicio;
    }
    return true;
}

void taskTestEncoder(void *params)
{
    if (!hal_i2c_init(HAL_I2C_BUS_A))
        supervisora_log("Error init BUS_I2C0");
    if (!hal_i2c_init(HAL_I2C_BUS_B))
        supervisora_log("Error init BUS_I2C1");
    if (!hal_time_init())
        supervisora_log("Error init Hal Time");
    float enc_izq = -99;
    float enc_der = -99;
    TickType_t ultimaActivacion = xTaskGetTickCount();
    if (encoder_init(ENC_DER))
    {
        supervisora_log("Error init ENC_DER");
    }
    if (encoder_init(ENC_IZQ))
    {
        supervisora_log("Error init ENC_IZQ");
    }

    uint32_t antTick, dspTick;
    uint8_t cantError = 0;
    uint8_t antError = 0;
    uint8_t errorIzq = 0;
    uint8_t errorDer = 0;
    char linea[128];
    bool activo = false;

    while (1)
    {
        bool estaba_activo = activo;
        activo = escuchar_modo(activo, activo ? 0 : portMAX_DELAY);
        if (!activo) continue;
        if (!estaba_activo) ultimaActivacion = xTaskGetTickCount();

        errorIzq = 0;
        errorDer = 0;
        antTick = hal_time_us();
        if (encoder_get_angle_rad(ENC_IZQ, &enc_izq))
        {
            encoder_get_error(ENC_IZQ, linea, 128);
            supervisora_log(linea);
            cantError++;
            errorIzq = 1;
        }

        snprintf(linea, sizeof(linea), "Tiempo que tardo ENC IZQ: %d", hal_time_elapsed_us(antTick));
        supervisora_log(linea);

        antTick = hal_time_us();
        if (encoder_get_angle_rad(ENC_DER, &enc_der))
        {
            encoder_get_error(ENC_DER, linea, 128);
            supervisora_log(linea);
            cantError++;
            errorDer = 1;
        }

        snprintf(linea, sizeof(linea), "Tiempo que tardo ENC IZQ: %d", hal_time_elapsed_us(antTick));
        supervisora_log(linea);

        if (antError < cantError)
        {
            snprintf(linea, sizeof(linea), "Lectura Encoder: Hubo %d errores", cantError);
            supervisora_log(linea);
            antError = cantError;
        }

        if (errorIzq == 0)
        {
            snprintf(linea, sizeof(linea), "Lectura Encoder: Izq= %.1f", enc_izq);
            supervisora_log(linea);
        }
        if (errorDer == 0)
        {
            snprintf(linea, sizeof(linea), "Lectura Encoder: Der= %.1f", enc_der);
            supervisora_log(linea);
        }

        vTaskDelayUntil(&ultimaActivacion, pdMS_TO_TICKS(100));
    }
}

void tarea_pose(void *params)
{
    hal_i2c_init(HAL_I2C_BUS_A);
    hal_i2c_init(HAL_I2C_BUS_B);
    encoder_init(ENC_IZQ);
    encoder_init(ENC_DER);

    Posicion pose = {0};
    float anterior_izq, anterior_der;

    const float pi = 3.14159265359f;
    TickType_t ultimaActivacion = xTaskGetTickCount();
    char linea[128];
    bool activo = false;

    while (1)
    {
        bool estaba_activo = activo;
        activo = escuchar_modo(activo, activo ? 0 : portMAX_DELAY);
        if (!activo) continue;

        // Al recibir RUN, tomar referencias nuevas y conservar la pose acumulada.
        if (!estaba_activo) {
            encoder_get_angle_rad(ENC_IZQ, &anterior_izq);
            encoder_get_angle_rad(ENC_DER, &anterior_der);
            ultimaActivacion = xTaskGetTickCount();
        }

        vTaskDelayUntil(&ultimaActivacion, pdMS_TO_TICKS(100));

        // 1. Leer encoders y calcular giros desde la lectura anterior.
        float enc_izq, enc_der;
        encoder_get_angle_rad(ENC_IZQ, &enc_izq);
        encoder_get_angle_rad(ENC_DER, &enc_der);

        VelocidadesRuedas giros = {
            .w_der = enc_der - anterior_der,
            .w_izq = enc_izq - anterior_izq
        };

        // Corregir el salto entre 0 y 2*pi (menos de media vuelta por muestra).
        if (giros.w_izq > pi) giros.w_izq -= 2.0f * pi;
        else if (giros.w_izq < -pi) giros.w_izq += 2.0f * pi;
        if (giros.w_der > pi) giros.w_der -= 2.0f * pi;
        else if (giros.w_der < -pi) giros.w_der += 2.0f * pi;

        anterior_izq = enc_izq;
        anterior_der = enc_der;

        // 2. Obtener avance (v, cm) y giro (w, rad) a partir de los giros.
        VelocidadesChasis incremento = cinematica_directa(giros);

        // 3. Transformar el avance local usando la orientacion media.
        Posicion local = {
            .x = incremento.v,
            .y = 0.0f,
            .theta = pose.theta + incremento.w / 2.0f
        };
        Posicion desplazamiento = transformar_a_marco_global(local);

        // 4. Acumular y publicar la pose: x, y en cm; theta en rad.
        pose_actualizar(&pose, desplazamiento.x, desplazamiento.y, incremento.w);
        snprintf(linea, sizeof(linea), "POSE x=%.3f y=%.3f theta=%.4f",
                 pose.x, pose.y, pose.theta);
        supervisora_log(linea);
    }
}

void taskTestMotores(void *params)
{
    drv8833_init();
    drv8833_set_pwm(MOTOR_A, 0);
    drv8833_set_pwm(MOTOR_B, 0);

    while (1)
    {
        // Esperar RUN con los motores detenidos.
        while (!escuchar_modo(false, portMAX_DELAY)) {}

        while (1)
        {
            // Avanzar 3s
            drv8833_set_pwm(MOTOR_A, 40);
            drv8833_set_pwm(MOTOR_B, 40);
            if (!esperar_paso_motor(pdMS_TO_TICKS(3000))) break;

            // Frenar 1s
            drv8833_set_pwm(MOTOR_A, 0);
            drv8833_set_pwm(MOTOR_B, 0);
            if (!esperar_paso_motor(pdMS_TO_TICKS(1000))) break;

            // Retroceder 3s
            drv8833_set_pwm(MOTOR_A, -40);
            drv8833_set_pwm(MOTOR_B, -40);
            if (!esperar_paso_motor(pdMS_TO_TICKS(3000))) break;

            // Frenar 1s
            drv8833_set_pwm(MOTOR_A, 0);
            drv8833_set_pwm(MOTOR_B, 0);
            if (!esperar_paso_motor(pdMS_TO_TICKS(1000))) break;

            // Girar Izq 2s
            drv8833_set_pwm(MOTOR_A, -40);
            drv8833_set_pwm(MOTOR_B, 40);
            if (!esperar_paso_motor(pdMS_TO_TICKS(2000))) break;

            // Frenar 1s
            drv8833_set_pwm(MOTOR_A, 0);
            drv8833_set_pwm(MOTOR_B, 0);
            if (!esperar_paso_motor(pdMS_TO_TICKS(1000))) break;

            // Girar Der 2s
            drv8833_set_pwm(MOTOR_A, 40);
            drv8833_set_pwm(MOTOR_B, -40);
            if (!esperar_paso_motor(pdMS_TO_TICKS(2000))) break;

            // Frenar 1s
            drv8833_set_pwm(MOTOR_A, 0);
            drv8833_set_pwm(MOTOR_B, 0);
            if (!esperar_paso_motor(pdMS_TO_TICKS(1000))) break;
        }

        drv8833_set_pwm(MOTOR_A, 0);
        drv8833_set_pwm(MOTOR_B, 0);
    }
}

void app_init(void)
{

    TaskHandle_t h_encoder = NULL;
    TaskHandle_t h_motor = NULL;

    BaseType_t ok_encoder = xTaskCreate(
        taskTestEncoder,
        "Test Encoder",
        256,
        NULL,
        1,
        &h_encoder);

    BaseType_t ok_motor = xTaskCreate(
        taskTestMotores,
        "Test Motores",
        256,
        NULL,
        1,
        &h_motor);

    sistema_base_registrar_control(h_encoder, h_motor, NULL);
    sistema_base_init();
}

void app_update(void)
{
#ifdef BOARD_ESP32
    vTaskDelay(pdMS_TO_TICKS(100));
#endif
}
