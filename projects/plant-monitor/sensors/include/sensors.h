#pragma once

struct SensorReadings {
  bool hasAir = false;
  float temperatureC = 0.0f;
  float humidityPct = 0.0f;

  bool hasSoil = false;
  int soilMoistureRaw = 0;
  int soilMoisturePct = 0;
};

void initSensors();
SensorReadings readSensors();
