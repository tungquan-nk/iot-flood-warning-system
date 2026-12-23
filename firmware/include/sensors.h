#ifndef SENSORS_H
#define SENSORS_H

#include "types.h"

void sensorsInit();
void sensorsUpdate(unsigned long nowMs);

float sensorsGetWaterLevelCm();
float sensorsGetRawDistanceCm();
float sensorsGetMedianDistanceCm();
float sensorsGetFilteredDistanceCm();
float sensorsGetLevelRateCmPerSec();  // Signed cm/s from +dh/dt (>0 rising, <0 falling)
float sensorsGetPumpFlowLpm();        // Non-negative L/min from pump-outlet YF-S401 (0 on node2)
AlertLevel sensorsGetAlertLevel();

#endif  // SENSORS_H
