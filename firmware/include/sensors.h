#ifndef SENSORS_H
#define SENSORS_H

#include "types.h"

void sensorsInit();
void sensorsUpdate(unsigned long nowMs);

float sensorsGetWaterLevelCm();
float sensorsGetRawDistanceCm();
float sensorsGetFlowRateLpm();
AlertLevel sensorsGetAlertLevel();

#endif  // SENSORS_H
