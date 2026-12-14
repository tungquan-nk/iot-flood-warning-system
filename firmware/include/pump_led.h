#ifndef PUMP_LED_H
#define PUMP_LED_H

#include "types.h"

void pumpLedInit();
void pumpApplyCommand(const PumpCommand& cmd);
void pumpUpdate(float waterLevelCm, float flowRateLpm, AlertLevel alert);
void ledUpdate(AlertLevel alert, unsigned long nowMs);

bool pumpIsActive();
ControlMode pumpGetMode();

#endif  // PUMP_LED_H
