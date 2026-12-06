#include "api_client.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecureBearSSL.h>

#if __has_include("secrets.h")
  #include "secrets.h"
#else
  #error "Missing include/secrets.h — copy include/secrets.h.example to include/secrets.h and fill in your Wi-Fi and API credentials."
#endif

bool connectWiFi(unsigned long timeoutMs) {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to Wi-Fi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Connected, IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }
  return false;
}

void disconnectWiFi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

void postReading(const SensorReadings& readings, uint64_t totalUptimeSec, uint32_t bootCount) {
  HTTPClient http;
  String url(API_URL);

  bool isHttps = url.startsWith("https://");
  BearSSL::WiFiClientSecure secureClient;
  WiFiClient plainClient;

  bool begun = false;
  if (isHttps) {
    secureClient.setInsecure();
    begun = http.begin(secureClient, url);
  } else {
    begun = http.begin(plainClient, url);
  }

  if (!begun) {
    Serial.println("HTTP begin failed");
    return;
  }

  http.setTimeout(15000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-API-Key", API_KEY);

  JsonDocument doc;
  doc["deviceId"] = WiFi.macAddress();
  if (readings.hasAir) {
    doc["temperatureC"] = readings.temperatureC;
    doc["humidityPct"] = constrain(readings.humidityPct, 0.0f, 100.0f);
  } else {
    doc["temperatureC"] = nullptr;
    doc["humidityPct"] = nullptr;
  }
  if (readings.hasSoil) {
    doc["soilMoisturePct"] = readings.soilMoisturePct;
  } else {
    doc["soilMoisturePct"] = nullptr;
  }
  doc["uptimeSeconds"] = totalUptimeSec;
  doc["bootCount"] = bootCount;

  String payload;
  serializeJson(doc, payload);
  Serial.print("Sending payload: ");
  Serial.println(payload);

  int statusCode = http.POST(payload);
  Serial.printf("POST status: %d\n", statusCode);
  if (statusCode > 0) {
    Serial.println(http.getString());
  } else {
    Serial.printf("POST error: %s\n", http.errorToString(statusCode).c_str());
  }
  http.end();
}
