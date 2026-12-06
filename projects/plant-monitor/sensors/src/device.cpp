#include "device.h"

#include <Arduino.h>

extern "C" {
  #include "user_interface.h"
}

namespace {

// RTC memory struct (must be a multiple of 4 bytes; 20 bytes here)
constexpr uint32_t RTC_MAGIC = 0x504C4E54;  // "PLNT"

struct RtcData {
  uint32_t magic;
  uint32_t bootCount;
  uint64_t uptimeMs;
  uint32_t checksum;
};

RtcData rtcData;

uint32_t calcChecksum(const RtcData& data) {
  return data.magic ^ data.bootCount ^ (uint32_t)(data.uptimeMs & 0xFFFFFFFF) ^
         (uint32_t)(data.uptimeMs >> 32);
}

void saveRtcStateBeforeSleep(uint64_t sleepSeconds) {
  rtcData.uptimeMs += millis() + (sleepSeconds * 1000ULL);
  rtcData.checksum = calcChecksum(rtcData);
  ESP.rtcUserMemoryWrite(0, (uint32_t*)&rtcData, sizeof(rtcData));
}

}  // namespace

void loadRtcState() {
  bool wokeFromSleep = (ESP.getResetInfoPtr()->reason == REASON_DEEP_SLEEP_AWAKE);
  bool validRtc = ESP.rtcUserMemoryRead(0, (uint32_t*)&rtcData, sizeof(rtcData)) &&
                  rtcData.magic == RTC_MAGIC &&
                  rtcData.checksum == calcChecksum(rtcData);

  if (wokeFromSleep && validRtc) {
    rtcData.bootCount += 1;
  } else {
    rtcData.magic = RTC_MAGIC;
    rtcData.bootCount = 1;
    rtcData.uptimeMs = 0;
  }
}

uint32_t getBootCount() {
  return rtcData.bootCount;
}

uint64_t getTotalUptimeSeconds() {
  return (rtcData.uptimeMs + millis()) / 1000ULL;
}

void enterDeepSleep(uint64_t sleepSeconds) {
  saveRtcStateBeforeSleep(sleepSeconds);
  Serial.printf("Entering deep sleep for %llu seconds...\n", sleepSeconds);
  Serial.flush();
  ESP.deepSleep(sleepSeconds * 1000000ULL);
}
