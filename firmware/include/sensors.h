#ifndef SENSORS_H
#define SENSORS_H

#include "types.h"

void sensorsInit();
void sensorsUpdate(unsigned long nowMs);

float sensorsGetWaterLevelCm();
float sensorsGetRawDistanceCm();
float sensorsGetDrainRateLpm();  // Signed L/min from -dh/dt (>0 draining, <0 rising)
float sensorsGetPumpFlowLpm();   // Non-negative L/min from pump-outlet YF-S401 (0 on node2)
AlertLevel sensorsGetAlertLevel();

#endif  // SENSORS_H
