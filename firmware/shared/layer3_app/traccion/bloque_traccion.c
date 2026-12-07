#include "bloque_traccion.h"
#include "driver_drv8833.h"
#include <math.h>


//=============================================================
// SEGURAMENTE HAYA QUE BORRAR ESTO O PONERLO EN OTRO LADO (TODO ESTA EN METROS)
#define WHEEL_RADIUS_M 0.022f // m
#define VEL_MAX 0.5f // m/s
#define VEL_RAMP 1.00f // m/s^2

//=============================================================
//Velocidad angular máxima y tasa
#define W_MAX (VEL_MAX / WHEEL_RADIUS_M) //rad/s
#define W_RATE (VEL_RAMP/ WHEEL_RADIUS_M) 

//Signos de Motores
#define MOTOR_IZQ_SIGNO (1.0f)
#define MOTOR_DER_SIGNO (-1.0f)

//Signos de Encoders 
#define ENC_IZQ_SIGNO (1.0f)
#define ENC_DER_SIGNO (1.0f)

//Parametros PI
#define MOTOR_IZQ_K 0.2f //Unidades rad/s. La entrada es % de PWM
#define MOTOR_DER_K 0.2f

#define MOTOR_IZQ_TAU_LA_S 0.1f
#define MOTOR_DER_TAU_LA_S 0.1f

#define TAU_LC_S 0.1f

#define MOTOR_IZQ_KP (MOTOR_IZQ_TAU_LA_S / (MOTOR_IZQ_K  * TAU_LC_S))
#define MOTOR_DER_KP (MOTOR_DER_TAU_LA_S / (MOTOR_DER_K  * TAU_LC_S))

#define MOTOR_IZQ_KI (MOTOR_IZQ_KP/ MOTOR_IZQ_TAU_LA_S)
#define MOTOR_DER_KI (MOTOR_DER_KP/ MOTOR_DER_TAU_LA_S)

typedef struct{
    float pwm_izq;
    float pwm_der;
} PWM_ruedas;

static Velocidad_ruedas integral = {0};
static Velocidad_ruedas ref_rampa = {0};

static float max(float n1, float n2)
{
    if (n1>=n2) return n1;
    else return n2;
}

static float saturar(float n, float max_val)
{
    if(n > max_val) return max_val;
    if(n < -max_val) return -max_val;
    return n;
}

static float rampa(float actual, float objetivo, float max_paso)
{
    float dif = objetivo - actual;
    if(dif > max_paso) dif = max_paso;
    if(dif < -max_paso) dif = -max_paso;
    return actual+dif;
}

static void adaptar_datos(Velocidad_ruedas *medida, Velocidad_ruedas *referencia, float dt)
{
    medida->w_izq *= ENC_IZQ_SIGNO;
    medida->w_der *= ENC_DER_SIGNO;

    // 2. Desaturación proporcional (conserva el radio de curvatura si pide > W_MAX)
    float max_ref = max(fabsf(referencia->w_izq), fabsf(referencia->w_der));
    if (max_ref > W_MAX) {
        float escala = W_MAX / max_ref;
        referencia->w_izq *= escala;
        referencia->w_der *= escala;
    }

    // 3. Rampa de aceleración (evita patinaje en arranques/frenadas bruscas)
    float max_paso = W_RATE * dt;
    ref_rampa.w_izq = rampa(ref_rampa.w_izq, referencia->w_izq, max_paso);
    ref_rampa.w_der = rampa(ref_rampa.w_der, referencia->w_der, max_paso);

    *referencia = ref_rampa;
}

void traccion_init()
{
    traccion_control_reset();
    drv8833_init();
}

void traccion_control_reset()
{
    ref_rampa = (Velocidad_ruedas){0};
    integral = (Velocidad_ruedas){0};
}

void traccion_frenar()
{
    traccion_control_reset();
    drv8833_brake();
}

void traccion_control_update(Velocidad_ruedas velocidad_actual, Velocidad_ruedas velocidad_referencia, float dt)
{
    adaptar_datos(&velocidad_actual, &velocidad_referencia, dt);

    Velocidad_ruedas error;
    error.w_izq = velocidad_referencia.w_izq - velocidad_actual.w_izq;
    error.w_der = velocidad_referencia.w_der - velocidad_actual.w_der;

    // Integración + Anti windup
    integral.w_izq = saturar((integral.w_izq + error.w_izq*dt),100.0f/MOTOR_IZQ_KI);
    integral.w_der = saturar((integral.w_der + error.w_der*dt),100.0f/MOTOR_DER_KI);
    
    PWM_ruedas salida;
    // Se satura la salida por las dudas, pero entre la rampa, desaturación de las refs y anti-windup casi que jamás debería dar pwm>100 la salida
    salida.pwm_izq = saturar((MOTOR_IZQ_KP*error.w_izq + MOTOR_IZQ_KI*integral.w_izq),100.0f); 
    salida.pwm_der = saturar((MOTOR_DER_KP*error.w_der + MOTOR_DER_KI*integral.w_der),100.0f); 

    drv8833_set_pwm(MOTOR_A,salida.pwm_izq*MOTOR_IZQ_SIGNO);
    drv8833_set_pwm(MOTOR_B,salida.pwm_der*MOTOR_DER_SIGNO);
}

