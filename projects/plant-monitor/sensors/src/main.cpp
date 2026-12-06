#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <DHT.h>
#include <ArduinoJson.h>

extern "C" {
  #include "user_interface.h"
}

#if __has_include("secrets.h")
  #include "secrets.h"
#else
  #error "Missing include/secrets.h — copy include/secrets.h.example to include/secrets.h and fill in your Wi-Fi and API credentials."
#endif

// Pins (NodeMCU labels -> GPIO)
#define DHT_PIN        D2    // GPIO4
#define DHT_TYPE       DHT22
#define SOIL_PWR_PIN   D5    // GPIO14
#define SOIL_ADC_PIN   A0

// Calibrate using raw A0 readings printed on Serial in dry air vs. water
const int SOIL_DRY_RAW = 850;
const int SOIL_WET_RAW = 350;

// Minimum raw A0 value to consider the soil sensor connected.
// On NodeMCU, an unconnected A0 is pulled toward GND (~0-10) by the onboard divider.
// Set to 0 if your probe is connected and reads near 0 when completely dry.
const int SOIL_MIN_CONNECTED_RAW = 15;

// Deep sleep interval (15 minutes)
const uint64_t SLEEP_SECONDS = 15 * 60;

// RTC memory struct (must be a multiple of 4 bytes; 20 bytes here)
const uint32_t RTC_MAGIC = 0x504C4E54; // "PLNT"
struct RtcData {
  uint32_t magic;
  uint32_t bootCount;
  uint64_t uptimeMs;
  uint32_t checksum;
};

RtcData rtcData;
DHT dht(DHT_PIN, DHT_TYPE);

uint32_t calcChecksum(const RtcData& data) {
  return data.magic ^ data.bootCount ^ (uint32_t)(data.uptimeMs & 0xFFFFFFFF) ^
         (uint32_t)(data.uptimeMs >> 32);
}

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

void saveRtcStateBeforeSleep() {
  rtcData.uptimeMs += millis() + (SLEEP_SECONDS * 1000ULL);
  rtcData.checksum = calcChecksum(rtcData);
  ESP.rtcUserMemoryWrite(0, (uint32_t*)&rtcData, sizeof(rtcData));
}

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

bool connectWiFi() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  Serial.print("Connecting to Wi-Fi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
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

void postReading(bool hasAir, float tempC, float humidity, bool hasSoil, int soilPct) {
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

  uint64_t totalUptimeSec = (rtcData.uptimeMs + millis()) / 1000ULL;

  JsonDocument doc;
  doc["deviceId"] = WiFi.macAddress();
  if (hasAir) {
    doc["temperatureC"] = tempC;
    doc["humidityPct"] = constrain(humidity, 0.0f, 100.0f);
  } else {
    doc["temperatureC"] = nullptr;
    doc["humidityPct"] = nullptr;
  }
  if (hasSoil) {
    doc["soilMoisturePct"] = soilPct;
  } else {
    doc["soilMoisturePct"] = nullptr;
  }
  doc["uptimeSeconds"] = totalUptimeSec;
  doc["bootCount"] = rtcData.bootCount;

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

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n--- Plant Monitor Boot ---");

  loadRtcState();
  Serial.printf("Boot #%lu\n", (unsigned long)rtcData.bootCount);

  pinMode(SOIL_PWR_PIN, OUTPUT);
  digitalWrite(SOIL_PWR_PIN, LOW);

  dht.begin();
  delay(2000);

  float humidity = dht.readHumidity();
  float tempC = dht.readTemperature();
  bool hasAir = !isnan(tempC) && !isnan(humidity) && humidity >= 0.0f && humidity <= 100.0f;

  int soilRaw = 0;
  int soilPct = 0;
  bool hasSoil = readSoilSensor(soilRaw, soilPct);

  if (hasAir) {
    Serial.printf("Air (DHT22): temp=%.1fC, humidity=%.1f%%\n", tempC, humidity);
  } else {
    Serial.println("Air (DHT22): none");
  }

  if (hasSoil) {
    Serial.printf("Soil (KS0049): %d%% (raw=%d)\n", soilPct, soilRaw);
  } else {
    Serial.printf("Soil (KS0049): none (raw=%d)\n", soilRaw);
  }

  if (hasAir || hasSoil) {
    if (connectWiFi()) {
      postReading(hasAir, tempC, humidity, hasSoil, soilPct);
    } else {
      Serial.println("Wi-Fi connection timeout");
    }
  } else {
    Serial.println("No sensors available; skipping upload");
  }

  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);

  saveRtcStateBeforeSleep();
  Serial.printf("Entering deep sleep for %llu seconds...\n", SLEEP_SECONDS);
  Serial.flush();
  ESP.deepSleep(SLEEP_SECONDS * 1000000ULL);
}

void loop() {
  // Unused with deep sleep
}
