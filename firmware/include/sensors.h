#ifndef SENSORS_H
#define SENSORS_H

#include "types.h"

void sensorsInit();
void sensorsUpdate(unsigned long nowMs);

float sensorsGetWaterLevelCm();
float sensorsGetRawDistanceCm();
float sensorsGetMedianDistanceCm();
float sensorsGetFilteredDistanceCm();
float sensorsGetLevelRateCmPerSec();  // cm/s có dấu (+dh/dt): >0 nước dâng, <0 nước rút
float sensorsGetPumpFlowLpm();        // L/phút đo ở đầu ra bơm YF-S401 (trên node_02 luôn bằng 0)
AlertLevel sensorsGetAlertLevel();

#endif  // SENSORS_H
