#include "sistema_base.h"
#include "FreeRTOS.h"
#include "driver_encoder.h"
#include "hal_time.h"
#include "task.h"
#include <string.h>
#include <stdio.h>
#include "hal_i2c.h"
#include "driver_drv8833.h"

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

    while (1)
    {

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

void taskTestMotores(void *params)
{
    drv8833_init();
    drv8833_set_pwm(MOTOR_A, 0);
    drv8833_set_pwm(MOTOR_B, 0);

    while (1)
    {
        // Avanzar 3s
        drv8833_set_pwm(MOTOR_A, 40);
        drv8833_set_pwm(MOTOR_B, 40);
        vTaskDelay(pdMS_TO_TICKS(3000));

        // Frenar 1s
        drv8833_set_pwm(MOTOR_A, 0);
        drv8833_set_pwm(MOTOR_B, 0);
        vTaskDelay(pdMS_TO_TICKS(1000));

        // Retroceder 3s
        drv8833_set_pwm(MOTOR_A, -40);
        drv8833_set_pwm(MOTOR_B, -40);
        vTaskDelay(pdMS_TO_TICKS(3000));

        // Frenar 1s
        drv8833_set_pwm(MOTOR_A, 0);
        drv8833_set_pwm(MOTOR_B, 0);
        vTaskDelay(pdMS_TO_TICKS(1000));

        // Girar Izq 2s
        drv8833_set_pwm(MOTOR_A, -40);
        drv8833_set_pwm(MOTOR_B, 40);
        vTaskDelay(pdMS_TO_TICKS(2000));

        // Frenar 1s
        drv8833_set_pwm(MOTOR_A, 0);
        drv8833_set_pwm(MOTOR_B, 0);
        vTaskDelay(pdMS_TO_TICKS(1000));

        // Girar Der 2s
        drv8833_set_pwm(MOTOR_A, 40);
        drv8833_set_pwm(MOTOR_B, -40);
        vTaskDelay(pdMS_TO_TICKS(2000));

        // Frenar 1s
        drv8833_set_pwm(MOTOR_A, 0);
        drv8833_set_pwm(MOTOR_B, 0);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_init(void)
{
    if (!sistema_base_init())
    {
        return;
    }

    BaseType_t ok_encoder = xTaskCreate(
        taskTestEncoder,
        "Test Encoder",
        256,
        NULL,
        1,
        NULL);

    BaseType_t ok_motor = xTaskCreate(
        taskTestMotores,
        "Test Motores",
        256,
        NULL,
        1,
        NULL);
}

void app_update(void)
{
#ifdef BOARD_ESP32
    vTaskDelay(pdMS_TO_TICKS(100));
#endif
}
