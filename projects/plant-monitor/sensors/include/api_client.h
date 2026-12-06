#pragma once

#include <cstdint>

#include "sensors.h"

bool connectWiFi(unsigned long timeoutMs = 15000);
void disconnectWiFi();
void postReading(const SensorReadings& readings, uint64_t totalUptimeSec, uint32_t bootCount);
