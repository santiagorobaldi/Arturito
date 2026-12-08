#ifndef POSE_H
#define POSE_H

#include "bloque_cinematica.h"

// Acumula el desplazamiento global (cm) y el giro (rad) sobre la pose.
void pose_actualizar(Posicion *pose, float dx, float dy, float dtheta);

#endif
