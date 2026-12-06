#include "sensors.h"

#include <Arduino.h>
#include <DHT.h>

namespace {

// Pins (NodeMCU labels -> GPIO)
constexpr uint8_t DHT_PIN = D2;       // GPIO4
constexpr uint8_t DHT_TYPE = DHT22;
constexpr uint8_t SOIL_PWR_PIN = D5;  // GPIO14
constexpr uint8_t SOIL_ADC_PIN = A0;

// Calibrate using raw A0 readings printed on Serial in dry air vs. water
constexpr int SOIL_DRY_RAW = 12;
constexpr int SOIL_WET_RAW = 332;

// Minimum raw A0 value to consider the soil sensor connected.
// Set to 0 when a resistive probe (e.g. KS0049) is connected so bone-dry soil reports 0% instead of none.
constexpr int SOIL_MIN_CONNECTED_RAW = 0;

DHT dht(DHT_PIN, DHT_TYPE);

bool readSoilSensor(int& rawOut, int& pctOut) {
  digitalWrite(SOIL_PWR_PIN, HIGH);
  delay(100);

  long sum = 0;
  for (int i = 0; i < 5; i++) {
    sum += analogRead(SOIL_ADC_PIN);
    delay(10);
  }
  digitalWrite(SOIL_PWR_PIN, LOW);

  rawOut = (int)(sum / 5);
  if (rawOut < SOIL_MIN_CONNECTED_RAW) {
    return false;
  }

  int pct = map(rawOut, SOIL_DRY_RAW, SOIL_WET_RAW, 0, 100);
  pctOut = constrain(pct, 0, 100);
  return true;
}

}  // namespace

void initSensors() {
  pinMode(SOIL_PWR_PIN, OUTPUT);
  digitalWrite(SOIL_PWR_PIN, LOW);

  dht.begin();
  delay(2000);
}

SensorReadings readSensors() {
  SensorReadings readings;

  float humidity = dht.readHumidity();
  float tempC = dht.readTemperature();
  readings.hasAir = !isnan(tempC) && !isnan(humidity) && humidity >= 0.0f && humidity <= 100.0f;
  if (readings.hasAir) {
    readings.temperatureC = tempC;
    readings.humidityPct = humidity;
    Serial.printf("Air (DHT22): temp=%.1fC, humidity=%.1f%%\n", readings.temperatureC, readings.humidityPct);
  } else {
    Serial.println("Air (DHT22): none");
  }

  readings.hasSoil = readSoilSensor(readings.soilMoistureRaw, readings.soilMoisturePct);
  if (readings.hasSoil) {
    Serial.printf("Soil (KS0049): %d%% (raw=%d)\n", readings.soilMoisturePct, readings.soilMoistureRaw);
  } else {
    Serial.printf("Soil (KS0049): none (raw=%d)\n", readings.soilMoistureRaw);
  }

  return readings;
}
