#include "pose.h"

// ----- INTERFAZ -----

// Actualiza la posicion y orientacion acumuladas.
void pose_actualizar(Posicion *pose, float dx, float dy, float dtheta) {
    pose->x += dx;
    pose->y += dy;
    pose->theta += dtheta;
}
