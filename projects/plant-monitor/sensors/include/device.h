#pragma once

#include <cstdint>

void loadRtcState();
uint32_t getBootCount();
uint64_t getTotalUptimeSeconds();
void enterDeepSleep(uint64_t sleepSeconds);
