#ifndef DRIVER_ENCODER_H
#define DRIVER_ENCODER_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef enum
    {
        ENC_IZQ = 0,
        ENC_DER = 1
    } encoder_t;

    typedef enum
    {
        ENCODER_OK = 0,
        ENCODER_ERROR,
        ENCODER_ERROR_ARGUMENT
    } encoder_status_t;

    /* Copia el mensaje de la última operación y lo trunca si es necesario.
       Devuelve false si no hay mensaje o los argumentos son inválidos. */
    bool encoder_get_error(encoder_t encoder, char *error, size_t capacity);
    encoder_status_t encoder_init(encoder_t encoder);
    encoder_status_t encoder_get_angle_rad(encoder_t encoder, float *value);

#ifdef __cplusplus
}
#endif

#endif // DRIVER_ENCODER_H
