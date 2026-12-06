#include <Arduino.h>

#include "api_client.h"
#include "device.h"
#include "sensors.h"

// Deep sleep interval (15 minutes)
constexpr uint64_t SLEEP_SECONDS = 15 * 60;

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n--- Plant Monitor Boot ---");

  loadRtcState();
  Serial.printf("Boot #%lu\n", (unsigned long)getBootCount());

  initSensors();
  SensorReadings readings = readSensors();

  if (readings.hasAir || readings.hasSoil) {
    if (connectWiFi()) {
      postReading(readings, getTotalUptimeSeconds(), getBootCount());
    } else {
      Serial.println("Wi-Fi connection timeout");
    }
  } else {
    Serial.println("No sensors available; skipping upload");
  }

  disconnectWiFi();
  enterDeepSleep(SLEEP_SECONDS);
}

void loop() {
  // Unused with deep sleep
}
