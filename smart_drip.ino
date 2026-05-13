#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>

#include <OneWire.h>
#include <DallasTemperature.h>

#include <Firebase_ESP_Client.h>
#include <time.h>

// =====================================================
// PIN CONFIG
// =====================================================
const int sensorPin = A0;

#define ONE_WIRE_BUS D2
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

#define RELAY_PIN D5

// Relay aktif HIGH (bukan active low)
// Jika lampu hijau menyala saat standby dengan konfigurasi LOW/HIGH,
// berarti relay Anda active HIGH
#define PUMP_ON HIGH
#define PUMP_OFF LOW

// =====================================================
// FIREBASE CONFIG
// =====================================================
#define API_KEY "AIzaSyCCoSzJ5qRmjgGY-5tHKq2AyUh6JFkMzdQ"
#define DATABASE_URL "https://smart-drip-iot-default-rtdb.firebaseio.com"

#define USER_EMAIL "smartdrip@gmail.com"
#define USER_PASSWORD "12345678"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// =====================================================
// TIME CONFIG
// =====================================================
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 25200; // WIB GMT+7
const int daylightOffset_sec = 0;

//hasil kalibrasi sensor kelembapan tanah
const int SOIL_DRY_RAW = 1023;
const int SOIL_WET_RAW = 0;

// =====================================================
// GLOBAL SENSOR DATA
// =====================================================
int soilRaw = 0;
float soilPercent = 0.0;
float currentTemp = 0.0;

float dailyTmax = -999.0;
float dailyTmin = 999.0;
int lastResetYday = -1;

// =====================================================
// ETc DATA
// =====================================================
float latestET0 = 0.0;
float latestETc = 0.0;
float latestRa = 0.0;
float latestKc = 0.0;
int latestPlantAge = 30;
float latestLatitude = -6.9757558;
float latestLongitude = 107.5762;

// =====================================================
// OPEN-METEO FORECAST DATA
// =====================================================
float forecastTmax = -999.0;
float forecastTmin = 999.0;
bool forecastValid = false;
unsigned long lastForecastAttempt = 0;
const unsigned long forecastRetryInterval = 3600000; // 1 jam

float yesterdayETc = 0.0;
float correctedETc = 0.0;
float correctionRatio = 1.0;

// =====================================================
// TIMER
// =====================================================
unsigned long lastSensorMillis = 0;
const unsigned long intervalSensor = 5000;

unsigned long lastEtcMillis = 0;
const unsigned long intervalEtc = 60000;
  
unsigned long lastControlMillis = 0;
const unsigned long intervalControl = 1000;

int lastSavedHour = -1;
int hourlyDataCounter = 0; // Counter untuk data_001, data_002, dst
String lastHistoryDate = ""; // Track tanggal untuk reset counter
int lastEtcHistoryHour = -1;

String lastScheduleRunKey = "";

// =====================================================
// NO_FUZZY_ETC COOLDOWN
// =====================================================
unsigned long lastPumpStopMillis = 0;
const unsigned long pumpCooldownMillis = 60000; // 60 detik cooldown

// =====================================================
// PUMP STATE
// =====================================================
bool pumpRunning = false;
unsigned long pumpStartMillis = 0;
unsigned long pumpDurationMillis = 0;

int runningDurationSec = 0;
int runningWaterVolume = 0;

String runningMode = "";
String pumpStartTime = "";

// =====================================================
// TABEL Ra NORTHERN HEMISPHERE
// Index latitude: 0,2,4,...,70 derajat
// Index bulan: 0=Jan, 1=Feb, ..., 11=Des
// =====================================================
const float RA_NORTH[36][12] = {
  {36.2, 37.5, 37.9, 36.8, 34.8, 33.4, 33.9, 35.7, 37.2, 37.4, 36.3, 35.6}, // 0
  {35.4, 37.0, 37.8, 37.1, 35.4, 34.2, 34.6, 36.1, 37.3, 37.0, 35.6, 34.8}, // 2
  {34.6, 36.4, 37.6, 37.4, 36.0, 35.0, 35.3, 36.5, 37.3, 36.6, 34.9, 33.9}, // 4
  {33.7, 35.8, 37.4, 37.6, 36.6, 35.7, 35.9, 36.9, 37.3, 36.1, 34.1, 32.9}, // 6
  {32.8, 35.2, 37.2, 37.8, 37.1, 36.3, 36.5, 37.2, 37.2, 35.6, 33.3, 32.0}, // 8
  {31.9, 34.5, 36.9, 37.9, 37.6, 37.0, 37.1, 37.5, 37.1, 35.1, 32.4, 31.0}, // 10
  {30.9, 33.8, 36.5, 38.0, 38.0, 37.6, 37.6, 37.8, 36.9, 34.5, 31.5, 30.0}, // 12
  {29.9, 33.1, 36.1, 38.1, 38.4, 38.1, 38.1, 38.0, 36.7, 33.9, 30.6, 28.9}, // 14
  {28.9, 32.3, 35.7, 38.1, 38.7, 38.6, 38.5, 38.1, 36.4, 33.2, 29.6, 27.9}, // 16
  {27.9, 31.5, 35.2, 38.0, 39.0, 39.1, 38.9, 38.2, 36.1, 32.5, 28.7, 26.8}, // 18
  {26.8, 30.6, 34.7, 37.9, 39.3, 39.5, 39.3, 38.3, 35.8, 31.8, 27.7, 25.6}, // 20
  {25.7, 29.7, 34.1, 37.8, 39.5, 40.0, 39.6, 38.4, 35.4, 31.0, 26.6, 24.5}, // 22
  {24.6, 28.8, 33.5, 37.6, 39.7, 40.3, 39.9, 38.3, 34.9, 30.2, 25.5, 23.3}, // 24
  {23.4, 27.8, 32.8, 37.4, 39.9, 40.6, 40.2, 38.3, 34.5, 29.3, 24.5, 22.2}, // 26
  {22.3, 26.8, 32.2, 37.1, 40.0, 40.9, 40.4, 38.2, 33.9, 28.5, 23.3, 21.0}, // 28
  {21.1, 25.8, 31.4, 36.8, 40.0, 41.2, 40.6, 38.0, 33.4, 27.6, 22.2, 19.8}, // 30
  {19.9, 24.8, 30.7, 36.5, 40.0, 41.4, 40.7, 37.9, 32.8, 26.6, 21.1, 18.5}, // 32
  {18.7, 23.7, 29.9, 36.1, 40.0, 41.6, 40.8, 37.6, 32.1, 25.6, 19.9, 17.3}, // 34
  {17.5, 22.6, 29.0, 35.7, 40.0, 41.7, 40.8, 37.4, 31.5, 24.6, 18.7, 16.1}, // 36
  {16.2, 21.5, 28.1, 35.2, 39.9, 41.8, 40.8, 37.0, 30.7, 23.6, 17.5, 14.8}, // 38
  {15.0, 20.4, 27.2, 34.7, 39.7, 41.9, 40.8, 36.7, 30.0, 22.5, 16.3, 13.6}, // 40
  {13.8, 19.2, 26.3, 34.1, 39.5, 41.9, 40.8, 36.3, 29.2, 21.4, 15.1, 12.4}, // 42
  {12.5, 18.0, 25.3, 33.5, 39.3, 41.9, 40.7, 35.9, 28.4, 20.3, 13.9, 11.1}, // 44
  {11.3, 16.9, 24.3, 32.9, 39.1, 41.9, 40.6, 35.4, 27.5, 19.2, 12.6, 9.9}, // 46
  {10.1, 15.7, 23.3, 32.2, 38.8, 41.8, 40.4, 34.9, 26.6, 18.1, 11.4, 8.7}, // 48
  {8.9, 14.4, 22.2, 31.5, 38.5, 41.7, 40.2, 34.4, 25.7, 16.9, 10.2, 7.5}, // 50
  {7.7, 13.2, 21.1, 30.8, 38.2, 41.6, 40.1, 33.8, 24.7, 15.7, 9.0, 6.4}, // 52
  {6.5, 12.0, 20.0, 30.0, 37.8, 41.5, 39.8, 33.2, 23.7, 14.5, 7.8, 5.2}, // 54
  {5.4, 10.8, 18.9, 29.2, 37.4, 41.4, 39.6, 32.6, 22.7, 13.3, 6.7, 4.2}, // 56
  {4.3, 9.6, 17.7, 28.4, 37.0, 41.3, 39.4, 32.0, 21.7, 12.1, 5.5, 3.1}, // 58
  {3.3, 8.3, 16.6, 27.5, 36.6, 41.2, 39.2, 31.3, 20.6, 10.9, 4.4, 2.2}, // 60
  {2.3, 7.1, 15.4, 26.6, 36.3, 41.2, 39.0, 30.6, 19.5, 9.7, 3.4, 1.3}, // 62
  {1.4, 5.9, 14.1, 25.8, 35.9, 41.2, 38.8, 30.0, 18.4, 8.5, 2.4, 0.6}, // 64
  {0.6, 4.8, 12.9, 24.8, 35.6, 41.4, 38.8, 29.3, 17.3, 7.2, 1.5, 0.1}, // 66
  {0.1, 3.7, 11.7, 23.9, 35.3, 42.0, 38.9, 28.6, 16.1, 6.0, 0.7, 0.0}, // 68
  {0.0, 2.6, 10.4, 23.0, 35.2, 42.5, 39.4, 28.0, 14.9, 4.9, 0.1, 0.0}  // 70
};

// =====================================================
// TABEL Ra SOUTHERN HEMISPHERE
// Index latitude: 0,2,4,...,70 derajat
// Index bulan: 0=Jan, 1=Feb, ..., 11=Des
// =====================================================
const float RA_SOUTH[36][12] = {
  {36.2, 37.5, 37.9, 36.8, 34.8, 33.4, 33.9, 35.7, 37.2, 37.4, 36.3, 35.6}, // 0
  {36.9, 37.9, 38.0, 36.4, 34.1, 32.6, 33.1, 35.2, 37.1, 37.7, 37.0, 36.4}, // 2
  {37.6, 38.3, 38.0, 36.0, 33.4, 31.8, 32.3, 34.6, 37.0, 38.0, 37.6, 37.2}, // 4
  {38.3, 38.7, 38.0, 35.6, 32.7, 30.9, 31.5, 34.0, 36.8, 38.2, 38.2, 38.0}, // 6
  {38.9, 39.0, 37.9, 35.1, 31.9, 30.0, 30.7, 33.4, 36.6, 38.4, 38.8, 38.7}, // 8
  {39.5, 39.3, 37.8, 34.6, 31.1, 29.1, 29.8, 32.8, 36.3, 38.5, 39.3, 39.4}, // 10
  {40.1, 39.6, 37.7, 34.0, 30.2, 28.1, 28.9, 32.1, 36.0, 38.6, 39.8, 40.0}, // 12
  {40.6, 39.7, 37.5, 33.4, 29.4, 27.2, 27.9, 31.3, 35.6, 38.7, 40.2, 40.6}, // 14
  {41.1, 39.9, 37.2, 32.8, 28.5, 26.2, 27.0, 30.6, 35.2, 38.7, 40.6, 41.2}, // 16
  {41.5, 40.0, 37.0, 32.1, 27.5, 25.1, 26.0, 29.8, 34.7, 38.7, 40.9, 41.7}, // 18
  {41.9, 40.0, 36.6, 31.3, 26.6, 24.1, 25.0, 28.9, 34.2, 38.6, 41.2, 42.1}, // 20
  {42.2, 40.1, 36.2, 30.6, 25.6, 23.0, 24.0, 28.1, 33.7, 38.4, 41.4, 42.6}, // 22
  {42.5, 40.0, 35.8, 29.8, 24.6, 21.9, 22.9, 27.2, 33.1, 38.3, 41.7, 43.0}, // 24
  {42.8, 39.9, 35.3, 29.0, 23.5, 20.8, 21.8, 26.3, 32.5, 38.0, 41.8, 43.3}, // 26
  {43.0, 39.8, 34.8, 28.1, 22.5, 19.7, 20.7, 25.3, 31.8, 37.8, 41.9, 43.6}, // 28
  {43.1, 39.6, 34.3, 27.2, 21.4, 18.5, 19.6, 24.3, 31.1, 37.5, 42.0, 43.9}, // 30
  {43.3, 39.4, 33.7, 26.3, 20.3, 17.4, 18.5, 23.3, 30.4, 37.1, 42.0, 44.1}, // 32
  {43.4, 39.2, 33.0, 25.3, 19.2, 16.2, 17.4, 22.3, 29.6, 36.7, 42.0, 44.3}, // 34
  {43.4, 38.9, 32.4, 24.3, 18.1, 15.1, 16.2, 21.2, 28.8, 36.3, 42.0, 44.4}, // 36
  {43.4, 38.5, 31.7, 23.3, 16.9, 13.9, 15.1, 20.2, 28.0, 35.8, 41.9, 44.5}, // 38
  {43.4, 38.1, 30.9, 22.3, 15.8, 12.8, 13.9, 19.1, 27.1, 35.3, 41.8, 44.6}, // 40
  {43.3, 37.7, 30.1, 21.2, 14.6, 11.6, 12.8, 18.0, 26.2, 34.7, 41.6, 44.6}, // 42
  {43.2, 37.2, 29.3, 20.1, 13.5, 10.5, 11.6, 16.8, 25.2, 34.1, 41.4, 44.6}, // 44
  {43.0, 36.7, 28.4, 19.0, 12.3, 9.3, 10.4, 15.7, 24.3, 33.5, 41.1, 44.6}, // 46
  {42.9, 36.2, 27.5, 17.9, 11.1, 8.2, 9.3, 14.6, 23.3, 32.8, 40.9, 44.5}, // 48
  {42.7, 35.6, 26.6, 16.7, 10.0, 7.1, 8.2, 13.4, 22.2, 32.1, 40.6, 44.5}, // 50
  {42.5, 35.0, 25.6, 15.6, 8.8, 6.0, 7.1, 12.2, 21.2, 31.4, 40.2, 44.4}, // 52
  {42.2, 34.3, 24.6, 14.4, 7.7, 4.9, 6.0, 11.1, 20.1, 30.6, 39.9, 44.3}, // 54
  {42.0, 33.7, 23.6, 13.2, 6.6, 3.9, 4.9, 9.9, 19.0, 29.8, 39.5, 44.1}, // 56
  {41.7, 33.0, 22.6, 12.0, 5.5, 2.9, 3.9, 8.7, 17.9, 28.9, 39.1, 44.0}, // 58
  {41.5, 32.3, 21.5, 10.8, 4.4, 2.0, 2.9, 7.6, 16.7, 28.1, 38.7, 43.9}, // 60
  {41.2, 31.5, 20.4, 9.6, 3.4, 1.2, 2.0, 6.4, 15.5, 27.2, 38.3, 43.9}, // 62
  {41.0, 30.8, 19.3, 8.4, 2.4, 0.6, 1.2, 5.3, 14.4, 26.3, 38.0, 43.9}, // 64
  {40.9, 30.0, 18.1, 7.2, 1.5, 0.1, 0.5, 4.2, 13.1, 25.4, 37.6, 44.1}, // 66
  {41.0, 29.3, 16.9, 6.0, 0.8, 0.0, 0.0, 3.2, 11.9, 24.4, 37.4, 44.7}, // 68
  {41.4, 28.6, 15.8, 4.9, 0.2, 0.0, 0.0, 2.2, 10.7, 23.5, 37.3, 45.3}  // 70
};

// =====================================================
// TIME FUNCTIONS
// =====================================================
bool getTimeInfo(struct tm &timeinfo) {
  time_t now = time(nullptr);

  if (now < 100000) {
    return false;
  }

  localtime_r(&now, &timeinfo);
  return true;
}

String twoDigits(int value) {
  if (value < 10) {
    return "0" + String(value);
  }
  return String(value);
}

String getTimestamp() {
  struct tm timeinfo;

  if (!getTimeInfo(timeinfo)) {
    return "1970-01-01T00:00:00";
  }

  String timestamp = String(timeinfo.tm_year + 1900) + "-";
  timestamp += twoDigits(timeinfo.tm_mon + 1) + "-";
  timestamp += twoDigits(timeinfo.tm_mday) + "T";
  timestamp += twoDigits(timeinfo.tm_hour) + ":";
  timestamp += twoDigits(timeinfo.tm_min) + ":";
  timestamp += twoDigits(timeinfo.tm_sec);

  return timestamp;
}

String getDateString() {
  struct tm timeinfo;

  if (!getTimeInfo(timeinfo)) {
    return "1970-01-01";
  }

  String dateStr = String(timeinfo.tm_year + 1900) + "-";
  dateStr += twoDigits(timeinfo.tm_mon + 1) + "-";
  dateStr += twoDigits(timeinfo.tm_mday);

  return dateStr;
}

String getCurrentHHMM() {
  struct tm timeinfo;

  if (!getTimeInfo(timeinfo)) {
    return "00:00";
  }

  return twoDigits(timeinfo.tm_hour) + ":" + twoDigits(timeinfo.tm_min);
}

void waitForTimeSync() {
  Serial.print("Sync NTP");

  unsigned long startMillis = millis();

  while (time(nullptr) < 100000 && millis() - startMillis < 15000) {
    Serial.print(".");
    delay(500);
  }

  Serial.println();

  if (time(nullptr) >= 100000) {
    Serial.println("NTP synced");
  } else {
    Serial.println("NTP sync timeout");
  }
}

// =====================================================
// SOIL FUNCTION
// =====================================================
float convertSoilRawToPercent(int rawValue) {
  float percent;

  if (SOIL_DRY_RAW > SOIL_WET_RAW) {
    percent = ((float)(SOIL_DRY_RAW - rawValue) / (SOIL_DRY_RAW - SOIL_WET_RAW)) * 100.0;
  } else {
    percent = ((float)(rawValue - SOIL_DRY_RAW) / (SOIL_WET_RAW - SOIL_DRY_RAW)) * 100.0;
  }

  percent = constrain(percent, 0.0, 100.0);
  return percent;
}

// =====================================================
// Kc & Ra FUNCTION
// =====================================================
float getKc(int plantAge) {
  if (plantAge <= 30) {
    return 0.60;
  } else if (plantAge <= 70) {
    return 0.60 + ((plantAge - 30) / 40.0) * (1.05 - 0.60);
  } else if (plantAge <= 180) {
    return 1.05;
  } else if (plantAge <= 210) {
    return 0.90;
  } else {
    return 0.90;
  }
}

float interpolateRa(const float table[36][12], float absLatitude, int monthIndex) {
  absLatitude = constrain(absLatitude, 0.0, 70.0);

  float position = absLatitude / 2.0;
  int lowerIndex = floor(position);
  int upperIndex = ceil(position);

  lowerIndex = constrain(lowerIndex, 0, 35);
  upperIndex = constrain(upperIndex, 0, 35);

  if (lowerIndex == upperIndex) {
    return table[lowerIndex][monthIndex];
  }

  float fraction = position - lowerIndex;
  float lowerValue = table[lowerIndex][monthIndex];
  float upperValue = table[upperIndex][monthIndex];

  return lowerValue + ((upperValue - lowerValue) * fraction);
}

float getRa(float latitude, int month) {
  int monthIndex = constrain(month - 1, 0, 11);
  float absLatitude = fabs(latitude);
  float raValue = 0.0;

  if (latitude < 0) {
    raValue = interpolateRa(RA_SOUTH, absLatitude, monthIndex);
  } else {
    raValue = interpolateRa(RA_NORTH, absLatitude, monthIndex);
  }

  return raValue / 2.45;
}

bool calculateETC(float tmax, float tmin, float ra, float kc, float &eto, float &etc) {
  float tempDiff = tmax - tmin;

  if (tempDiff <= 0.1) {
    eto = 0.0;
    etc = 0.0;
    return false;
  }

  float tmean = (tmax + tmin) / 2.0;

  eto = 0.0023 * (tmean + 17.8) * sqrt(tempDiff) * ra;
  etc = eto * kc;

  return true;
}

// =====================================================
// FUZZY MEMBERSHIP - SOIL
// =====================================================
float mfSoilKering(float x) {
  if (x <= 40) return 1.0;
  if (x > 40 && x < 60) return (60.0 - x) / (60.0 - 40.0);
  return 0.0;
}

float mfSoilLembap(float x) {
  if (x <= 40 || x >= 80) return 0.0;
  if (x > 40 && x < 60) return (x - 40.0) / (60.0 - 40.0);
  if (x == 60) return 1.0;
  if (x > 60 && x < 80) return (80.0 - x) / (80.0 - 60.0);
  return 0.0;
}

float mfSoilBasah(float x) {
  if (x <= 60) return 0.0;
  if (x > 60 && x < 80) return (x - 60.0) / (80.0 - 60.0);
  return 1.0;
}

// =====================================================
// FUZZY MEMBERSHIP - ETc
// =====================================================
float mfEtcRendah(float x) {
  if (x <= 1.7) return 1.0;
  if (x > 1.7 && x < 3.5) return (3.5 - x) / (3.5 - 1.7);
  return 0.0;
}

float mfEtcSedang(float x) {
  if (x <= 2.0 || x >= 6.0) return 0.0;
  if (x > 2.0 && x < 4.0) return (x - 2.0) / (4.0 - 2.0);
  if (x == 4.0) return 1.0;
  if (x > 4.0 && x < 6.0) return (6.0 - x) / (6.0 - 4.0);
  return 0.0;
}

float mfEtcTinggi(float x) {
  if (x <= 4.5) return 0.0;
  if (x > 4.5 && x < 6.3) return (x - 4.5) / (6.3 - 4.5);
  return 1.0;
}

// =====================================================
// FUZZY MEMBERSHIP - OUTPUT DURASI
// =====================================================
float mfDurasiSingkat(float x) {
  if (x <= 14) return 1.0;
  if (x > 14 && x < 30) return (30.0 - x) / (30.0 - 14.0);
  return 0.0;
}

float mfDurasiSedang(float x) {
  if (x <= 14 || x >= 50) return 0.0;
  if (x > 14 && x < 32) return (x - 14.0) / (32.0 - 14.0);
  if (x == 32) return 1.0;
  if (x > 32 && x < 50) return (50.0 - x) / (50.0 - 32.0);
  return 0.0;
}

float mfDurasiLama(float x) {
  if (x <= 35) return 0.0;
  if (x > 35 && x < 50) return (x - 35.0) / (50.0 - 35.0);
  return 1.0;
}

// =====================================================
// FUZZY MAMDANI
// Input:
// - etcValue = ETc mm/hari
// - soilValue = kelembapan tanah persen
// Output:
// - durasi irigasi detik
// =====================================================
float fuzzyMamdani(float etcValue, float soilValue) {
  float soilKering = mfSoilKering(soilValue);
  float soilLembap = mfSoilLembap(soilValue);
  float soilBasah = mfSoilBasah(soilValue);

  float etcRendah = mfEtcRendah(etcValue);
  float etcSedang = mfEtcSedang(etcValue);
  float etcTinggi = mfEtcTinggi(etcValue);

  float outSingkat = 0.0;
  float outSedang = 0.0;
  float outLama = 0.0;

  // Rule 1: Kering AND Rendah -> Sedang
  outSedang = max(outSedang, min(soilKering, etcRendah));

  // Rule 2: Kering AND Sedang -> Lama
  outLama = max(outLama, min(soilKering, etcSedang));

  // Rule 3: Kering AND Tinggi -> Lama
  outLama = max(outLama, min(soilKering, etcTinggi));

  // Rule 4: Lembap AND Rendah -> Singkat
  outSingkat = max(outSingkat, min(soilLembap, etcRendah));

  // Rule 5: Lembap AND Sedang -> Sedang
  outSedang = max(outSedang, min(soilLembap, etcSedang));

  // Rule 6: Lembap AND Tinggi -> Lama
  outLama = max(outLama, min(soilLembap, etcTinggi));

  // Rule 7: Basah AND Rendah -> Singkat
  outSingkat = max(outSingkat, min(soilBasah, etcRendah));

  // Rule 8: Basah AND Sedang -> Singkat
  outSingkat = max(outSingkat, min(soilBasah, etcSedang));

  // Rule 9: Basah AND Tinggi -> Sedang
  outSedang = max(outSedang, min(soilBasah, etcTinggi));

  float numerator = 0.0;
  float denominator = 0.0;

  // Defuzzifikasi centroid diskrit, domain 0-50 detik
  for (int x = 0; x <= 50; x++) {
    float muSingkat = min(outSingkat, mfDurasiSingkat(x));
    float muSedang = min(outSedang, mfDurasiSedang(x));
    float muLama = min(outLama, mfDurasiLama(x));

    float aggregatedMu = max(muSingkat, max(muSedang, muLama));

    numerator += aggregatedMu * x;
    denominator += aggregatedMu;
  }

  if (denominator == 0.0) {
    return 0.0;
  }

  return numerator / denominator;
}

// =====================================================
// OPEN-METEO API FETCH
// =====================================================
bool fetchOpenMeteoForecast(float latitude, float longitude, float &tmax, float &tmin) {
  WiFiClient client;
  HTTPClient http;

  String url = "http://api.open-meteo.com/v1/forecast?latitude=";
  url += String(latitude, 6);
  url += "&longitude=";
  url += String(longitude, 6);
  url += "&daily=temperature_2m_max,temperature_2m_min&forecast_days=1&timezone=Asia%2FJakarta";

  Serial.println("[METEO] Fetching forecast...");
  Serial.print("[METEO] URL: ");
  Serial.println(url);

  http.begin(client, url);
  http.setTimeout(10000); // 10 detik timeout

  int httpCode = http.GET();

  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();
    Serial.println("[METEO] Response received");

    DynamicJsonDocument doc(2048);
    DeserializationError error = deserializeJson(doc, payload);

    if (error) {
      Serial.print("[METEO] JSON parse error: ");
      Serial.println(error.c_str());
      http.end();
      return false;
    }

    if (doc.containsKey("daily")) {
      JsonObject daily = doc["daily"];
      
      if (daily.containsKey("temperature_2m_max") && daily.containsKey("temperature_2m_min")) {
        JsonArray maxArray = daily["temperature_2m_max"];
        JsonArray minArray = daily["temperature_2m_min"];

        if (maxArray.size() > 0 && minArray.size() > 0) {
          tmax = maxArray[0];
          tmin = minArray[0];

          Serial.print("[METEO] Forecast Tmax: ");
          Serial.println(tmax);
          Serial.print("[METEO] Forecast Tmin: ");
          Serial.println(tmin);

          http.end();
          return true;
        }
      }
    }

    Serial.println("[METEO] Invalid response structure");
    http.end();
    return false;

  } else {
    Serial.print("[METEO] HTTP error: ");
    Serial.println(httpCode);
    http.end();
    return false;
  }
}

// =====================================================
// ETC CORRECTION CALCULATION
// =====================================================
void calculateCorrectedETc() {
  Serial.println("\n[CORR] === ETc CORRECTION ===");

  // Baca ETc kemarin dari Firebase
  if (Firebase.ready()) {
    if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/yesterday/etc_value")) {
      yesterdayETc = fbdo.floatData();
      Serial.print("[CORR] Yesterday ETc: ");
      Serial.println(yesterdayETc);
    } else {
      yesterdayETc = latestETc; // fallback ke ETc saat ini
      Serial.println("[CORR] No yesterday data, using current ETc");
    }
  }

  // Jika belum ada forecast atau sudah lewat 1 jam, coba fetch lagi
  if (!forecastValid || (millis() - lastForecastAttempt >= forecastRetryInterval)) {
    lastForecastAttempt = millis();
    
    forecastValid = fetchOpenMeteoForecast(latestLatitude, latestLongitude, forecastTmax, forecastTmin);

    if (forecastValid && Firebase.ready()) {
      // Simpan forecast ke Firebase
      FirebaseJson forecastJson;
      forecastJson.set("tmax_forecast", forecastTmax);
      forecastJson.set("tmin_forecast", forecastTmin);
      forecastJson.set("timestamp", getTimestamp());
      
      Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/forecast", &forecastJson);
    }
  }

  if (!forecastValid) {
    Serial.println("[CORR] No valid forecast, using yesterday ETc directly");
    correctedETc = yesterdayETc;
    correctionRatio = 1.0;
    latestETc = correctedETc;
    return;
  }

  // Hitung ETc forecast dari prediksi cuaca
  float etcForecast = 0.0;
  float et0Forecast = 0.0;
  
  if (calculateETC(forecastTmax, forecastTmin, latestRa, latestKc, et0Forecast, etcForecast)) {
    Serial.print("[CORR] ETc Forecast: ");
    Serial.println(etcForecast);
  } else {
    Serial.println("[CORR] Failed to calculate forecast ETc");
    correctedETc = yesterdayETc;
    correctionRatio = 1.0;
    latestETc = correctedETc;
    return;
  }

  // Hitung ETc baseline dari data kemarin (untuk referensi)
  float yesterdayTmax = dailyTmax;
  float yesterdayTmin = dailyTmin;
  
  // Coba baca Tmax/Tmin kemarin dari Firebase
  if (Firebase.ready()) {
    if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/yesterday/tmax")) {
      yesterdayTmax = fbdo.floatData();
    }
    if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/yesterday/tmin")) {
      yesterdayTmin = fbdo.floatData();
    }
  }

  float etcBaseline = 0.0;
  float et0Baseline = 0.0;
  
  if (calculateETC(yesterdayTmax, yesterdayTmin, latestRa, latestKc, et0Baseline, etcBaseline)) {
    Serial.print("[CORR] ETc Baseline: ");
    Serial.println(etcBaseline);
  } else {
    Serial.println("[CORR] Failed to calculate baseline ETc");
    correctedETc = yesterdayETc;
    correctionRatio = 1.0;
    latestETc = correctedETc;
    return;
  }

  // Hitung correction ratio
  if (etcBaseline > 0.1) {
    correctionRatio = etcForecast / etcBaseline;
    correctionRatio = constrain(correctionRatio, 0.70, 1.30);
  } else {
    correctionRatio = 1.0;
  }

  // Hitung corrected ETc
  correctedETc = yesterdayETc * correctionRatio;

  Serial.print("[CORR] Correction Ratio: ");
  Serial.println(correctionRatio);
  Serial.print("[CORR] Corrected ETc: ");
  Serial.println(correctedETc);

  // Update latestETc dengan corrected value
  latestETc = correctedETc;

  // Simpan ke Firebase
  if (Firebase.ready()) {
    FirebaseJson corrJson;
    corrJson.set("yesterday_etc", yesterdayETc);
    corrJson.set("etc_forecast", etcForecast);
    corrJson.set("etc_baseline", etcBaseline);
    corrJson.set("correction_ratio", correctionRatio);
    corrJson.set("corrected_etc", correctedETc);
    corrJson.set("source", "open_meteo");
    corrJson.set("timestamp", getTimestamp());

    Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/corrected", &corrJson);
  }

  Serial.println("[CORR] ======================");
}

// =====================================================
// SENSOR READ
// =====================================================
void readSensors() {
  soilRaw = analogRead(sensorPin);
  soilPercent = convertSoilRawToPercent(soilRaw);

  sensors.requestTemperatures();
  float tempRead = sensors.getTempCByIndex(0);

  Serial.print("Temp Raw: ");
  Serial.println(tempRead); 
  
  if (tempRead > -50 && tempRead < 100) {
    currentTemp = tempRead;

    struct tm timeinfo;

    if (getTimeInfo(timeinfo)) {
      // Deteksi ganti hari - simpan ETc kemarin sebelum reset
      if (timeinfo.tm_yday != lastResetYday) {
        Serial.println("\n[ETC] === DAY CHANGE DETECTED ===");
        
        // Simpan ETc hari ini sebagai "yesterday" untuk besok
        if (Firebase.ready() && latestETc > 0) {
          FirebaseJson yesterdayJson;
          yesterdayJson.set("etc_value", latestETc);
          yesterdayJson.set("tmax", dailyTmax);
          yesterdayJson.set("tmin", dailyTmin);
          yesterdayJson.set("date", getDateString());
          yesterdayJson.set("timestamp", getTimestamp());

          if (Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/yesterday", &yesterdayJson)) {
            Serial.println("[ETC] Yesterday ETc saved");
          }
        }

        // Reset Tmax/Tmin untuk hari baru
        lastResetYday = timeinfo.tm_yday;
        dailyTmax = currentTemp;
        dailyTmin = currentTemp;
        
        // Reset forecast flag untuk fetch ulang
        forecastValid = false;
        
        Serial.println("[ETC] Tmax/Tmin reset for new day");
        Serial.println("[ETC] ============================");
      } else {
        if (currentTemp > dailyTmax) dailyTmax = currentTemp;
        if (currentTemp < dailyTmin) dailyTmin = currentTemp;
      }
    }
  }

  Serial.println("\n=== SENSOR ===");
  Serial.print("Soil Raw: ");
  Serial.println(soilRaw);

  Serial.print("Soil Percent: ");
  Serial.println(soilPercent);

  Serial.print("Temperature: ");
  Serial.println(currentTemp);

  Serial.print("Tmax: ");
  Serial.println(dailyTmax);

  Serial.print("Tmin: ");
  Serial.println(dailyTmin);
  Serial.println("==============");
}

// =====================================================
// FIREBASE - SENSOR DATA
// =====================================================
void updateSensorLatest() {
  if (!Firebase.ready()) return;

  FirebaseJson json;
  json.set("soil_moisture", soilPercent);
  json.set("temperature", currentTemp);
  json.set("timestamp", getTimestamp());

  // Update latest
  if (Firebase.RTDB.setJSON(&fbdo, "/sensor_data/latest", &json)) {
    Serial.println("Sensor latest updated");
  } else {
    Serial.print("Sensor latest error: ");
    Serial.println(fbdo.errorReason());
  }

  // History & Daily log - simpan setiap jam dengan format data_001, data_002, dst
  struct tm timeinfo;
  if (getTimeInfo(timeinfo)) {
    if (timeinfo.tm_min == 0 && timeinfo.tm_hour != lastSavedHour) {
      lastSavedHour = timeinfo.tm_hour;

      String dateStr = getDateString();

      // Reset counter jika ganti hari
      if (dateStr != lastHistoryDate) {
        lastHistoryDate = dateStr;
        hourlyDataCounter = 0;
      }

      hourlyDataCounter++;
      
      // Format: data_001, data_002, ..., data_024
      String dataKey = "data_";
      if (hourlyDataCounter < 10) {
        dataKey += "00" + String(hourlyDataCounter);
      } else if (hourlyDataCounter < 100) {
        dataKey += "0" + String(hourlyDataCounter);
      } else {
        dataKey += String(hourlyDataCounter);
      }

      // Simpan ke history
      String historyPath = "/sensor_data/history/" + dateStr + "/" + dataKey;
      if (Firebase.RTDB.setJSON(&fbdo, historyPath.c_str(), &json)) {
        Serial.print("History saved: ");
        Serial.println(dataKey);
      } else {
        Serial.print("History error: ");
        Serial.println(fbdo.errorReason());
      }

      // Simpan ke daily_log dengan push key
      String dailyLogPath = "/sensor_data/daily_log/" + dateStr;
      if (Firebase.RTDB.pushJSON(&fbdo, dailyLogPath.c_str(), &json)) {
        Serial.println("Daily log saved");
      } else {
        Serial.print("Daily log error: ");
        Serial.println(fbdo.errorReason());
      }
    }
  }
}

// =====================================================
// FIREBASE - ETc CALCULATION
// =====================================================
void updateEtcCalculation() {
  if (!Firebase.ready()) return;

  struct tm timeinfo;

  if (!getTimeInfo(timeinfo)) {
    Serial.println("[ETC] Time not ready, skip ETc");
    return;
  }

  int plantAge = 71;
  float latitude = -6.9757558;
  float longitude = 107.5762;

  if (Firebase.RTDB.getInt(&fbdo, "/plant_config/latest/plant_age")) {
    plantAge = fbdo.intData();
  }

  if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/latitude")) {
    latitude = fbdo.floatData();
  }

  if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/longitude")) {
    longitude = fbdo.floatData();
  }

  int currentMonth = timeinfo.tm_mon + 1;

  float kc = getKc(plantAge);
  float ra = getRa(latitude, currentMonth);

  float eto = 0.0;
  float etc = 0.0;

  bool etcValid = calculateETC(dailyTmax, dailyTmin, ra, kc, eto, etc);

  latestPlantAge = plantAge;
  latestLatitude = latitude;
  latestLongitude = longitude;
  latestKc = kc;
  latestRa = ra;

  if (etcValid) {
    latestET0 = eto;
    latestETc = etc;
  }

  FirebaseJson json;
  json.set("eto_value", latestET0);
  json.set("etc_value", latestETc);
  json.set("tmax", dailyTmax);
  json.set("tmin", dailyTmin);
  json.set("tmean", (dailyTmax + dailyTmin) / 2.0);
  json.set("ra", latestRa);
  json.set("kc", latestKc);
  json.set("plant_age", latestPlantAge);
  json.set("latitude", latestLatitude);
  json.set("longitude", latestLongitude);
  json.set("calculation_date", getDateString());
  json.set("timestamp", getTimestamp());

  if (Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/latest", &json)) {
    Serial.println("[ETC] Latest updated");
  } else {
    Serial.print("[ETC] Latest error: ");
    Serial.println(fbdo.errorReason());
  }

  if (timeinfo.tm_min == 0 && timeinfo.tm_hour != lastEtcHistoryHour) {
    lastEtcHistoryHour = timeinfo.tm_hour;

    if (Firebase.RTDB.pushJSON(&fbdo, "/etc_calculation/history", &json)) {
      Serial.println("[ETC] History saved");
    } else {
      Serial.print("[ETC] History error: ");
      Serial.println(fbdo.errorReason());
    }
  }

  Serial.println("\n=== ETc ===");
  Serial.print("Plant Age: ");
  Serial.println(latestPlantAge);

  Serial.print("Latitude: ");
  Serial.println(latestLatitude);

  Serial.print("Longitude: ");
  Serial.println(latestLongitude);

  Serial.print("Ra: ");
  Serial.println(latestRa);

  Serial.print("Kc: ");
  Serial.println(latestKc);

  Serial.print("ET0: ");
  Serial.println(latestET0);

  Serial.print("ETc: ");
  Serial.println(latestETc);
  Serial.println("===========");

  // Hitung corrected ETc dengan prediksi cuaca
  calculateCorrectedETc();
}

// =====================================================
// FIREBASE - FUZZY RESULT
// =====================================================
void saveFuzzyResult(float etcValue, float soilValue, int durationSec) {
  if (!Firebase.ready()) return;

  FirebaseJson json;
  json.set("etc_value", etcValue);
  json.set("soil_moisture", soilValue);
  json.set("output_duration", durationSec);
  json.set("timestamp", getTimestamp());

  if (Firebase.RTDB.setJSON(&fbdo, "/fuzzy_result/latest", &json)) {
    Serial.println("Fuzzy latest updated");
  } else {
    Serial.print("Fuzzy latest error: ");
    Serial.println(fbdo.errorReason());
  }

  if (Firebase.RTDB.pushJSON(&fbdo, "/fuzzy_result/history", &json)) {
    Serial.println("Fuzzy history saved");
  } else {
    Serial.print("Fuzzy history error: ");
    Serial.println(fbdo.errorReason());
  }
}

// =====================================================
// FIREBASE - IRRIGATION LOG
// =====================================================
int getFlowRate() {
  int flowRate = 20;

  if (Firebase.ready()) {
    if (Firebase.RTDB.getInt(&fbdo, "/system_control/flow_rate_ml_per_sec")) {
      flowRate = fbdo.intData();
    }
  }

  return flowRate;
}

void saveIrrigationLog(String mode, String startTime, String endTime, int durationSec, int waterVolume) {
  if (!Firebase.ready()) return;

  FirebaseJson json;
  json.set("duration", durationSec);
  json.set("start_time", startTime);
  json.set("end_time", endTime);
  json.set("mode", mode);
  json.set("water_volume", waterVolume);

  // Update latest
  if (Firebase.RTDB.setJSON(&fbdo, "/irrigation_log/latest", &json)) {
    Serial.println("Irrigation latest updated");
  } else {
    Serial.print("Irrigation latest error: ");
    Serial.println(fbdo.errorReason());
  }

  // Simpan ke history dengan struktur: /irrigation_log/history/{tanggal}/{pushKey}
  String dateStr = getDateString();
  String historyPath = "/irrigation_log/history/" + dateStr;

  if (Firebase.RTDB.pushJSON(&fbdo, historyPath.c_str(), &json)) {
    Serial.println("Irrigation history saved");
  } else {
    Serial.print("Irrigation history error: ");
    Serial.println(fbdo.errorReason());
  }
}

// =====================================================
// PUMP CONTROL
// =====================================================
void startPump(int durationSec, String mode) {
  if (pumpRunning) {
    Serial.println("Pump already running");
    return;
  }

  if (durationSec <= 0) {
    Serial.println("Duration 0, pump not started");
    return;
  }

  durationSec = constrain(durationSec, 1, 50);

  runningDurationSec = durationSec;
  runningMode = mode;
  pumpStartTime = getTimestamp();

  int flowRate = getFlowRate();
  runningWaterVolume = runningDurationSec * flowRate;

  pumpDurationMillis = (unsigned long)runningDurationSec * 1000UL;
  pumpStartMillis = millis();
  pumpRunning = true;

  digitalWrite(RELAY_PIN, PUMP_ON);

  if (Firebase.ready()) {
    Firebase.RTDB.setBool(&fbdo, "/system_control/pump_status", true);
  }

  Serial.println("\n=== PUMP START ===");
  Serial.print("Mode: ");
  Serial.println(runningMode);
  Serial.print("Duration: ");
  Serial.println(runningDurationSec);
  Serial.print("Water Volume: ");
  Serial.println(runningWaterVolume);
  Serial.println("==================");
}

void updatePump() {
  if (!pumpRunning) return;

  if (millis() - pumpStartMillis >= pumpDurationMillis) {
    digitalWrite(RELAY_PIN, PUMP_OFF);
    pumpRunning = false;

    // Catat waktu pompa berhenti untuk cooldown
    lastPumpStopMillis = millis();

    String endTime = getTimestamp();

    if (Firebase.ready()) {
      Firebase.RTDB.setBool(&fbdo, "/system_control/pump_status", false);
    }

    saveIrrigationLog(runningMode, pumpStartTime, endTime, runningDurationSec, runningWaterVolume);

    Serial.println("\n=== PUMP STOP ===");
    Serial.println("=================");
  }
}

void handleManualPump() {
  if (!Firebase.ready()) return;
  if (pumpRunning) return;

  if (Firebase.RTDB.getBool(&fbdo, "/system_control/pump_status")) {
    bool pumpStatus = fbdo.boolData();

    if (pumpStatus) {
      digitalWrite(RELAY_PIN, PUMP_ON);
      Serial.println("Manual Pump: ON");
    } else {
      digitalWrite(RELAY_PIN, PUMP_OFF);
      Serial.println("Manual Pump: OFF");
    }
  } else {
    Serial.print("Manual pump read error: ");
    Serial.println(fbdo.errorReason());
  }
}

// =====================================================
// SCHEDULE CHECK
// =====================================================
bool isScheduleNow(String &scheduleKey) {
  if (!Firebase.ready()) return false;

  bool scheduleActive = false;

  if (Firebase.RTDB.getBool(&fbdo, "/system_control/schedule/is_active")) {
    scheduleActive = fbdo.boolData();
  }

  if (!scheduleActive) {
    return false;
  }

  String currentHHMM = getCurrentHHMM();
  String today = getDateString();

  // Baca jumlah jadwal dari Firebase, fallback ke 5 jika gagal
  int scheduleCount = 5;
  if (Firebase.RTDB.getInt(&fbdo, "/system_control/schedule/count")) {
    scheduleCount = fbdo.intData();
  }

  for (int i = 0; i < scheduleCount; i++) {
    String path = "/system_control/schedule/times/" + String(i);

    if (Firebase.RTDB.getString(&fbdo, path.c_str())) {
      String scheduleTime = fbdo.stringData();
      scheduleTime.trim();

      if (scheduleTime == currentHHMM) {
        scheduleKey = today + " " + currentHHMM;
        return true;
      }
    }
  }

  return false;
}

// =====================================================
// AUTO FUZZY IRRIGATION
// =====================================================
void runEtcFuzzyIrrigation() {
  if (pumpRunning) return;

  float durationFloat = fuzzyMamdani(latestETc, soilPercent);
  int durationSec = round(durationFloat);

  durationSec = constrain(durationSec, 0, 50);

  Serial.println("\n=== FUZZY RESULT ===");
  Serial.print("ETc: ");
  Serial.println(latestETc);

  Serial.print("Soil: ");
  Serial.println(soilPercent);

  Serial.print("Duration: ");
  Serial.println(durationSec);
  Serial.println("====================");

  saveFuzzyResult(latestETc, soilPercent, durationSec);

  if (durationSec > 0) {
    startPump(durationSec, "ETC_FUZZY");
  }
}

void runFuzzyOnlyIrrigation() {
  if (pumpRunning) return;

  int durationSec = 0;

  if (soilPercent <= 40) {
    durationSec = 45;
  } else if (soilPercent > 40 && soilPercent < 80) {
    durationSec = 30;
  } else {
    durationSec = 14;
  }

  saveFuzzyResult(0.0, soilPercent, durationSec);

  if (durationSec > 0) {
    startPump(durationSec, "FUZZY_ONLY");
  }
}

// =====================================================
// NO_FUZZY_ETC MODE HANDLER
// =====================================================
void handleNoFuzzyEtc() {
  if (pumpRunning) {
    Serial.println("Pump running, skip NO_FUZZY_ETC check");
    return;
  }

  Serial.println("\n=== NO_FUZZY_ETC MODE ===");
  Serial.print("Soil: ");
  Serial.println(soilPercent);

  if (soilPercent < 40) {
    // Cek cooldown - pastikan sudah lewat 60 detik sejak pompa terakhir berhenti
    if (lastPumpStopMillis > 0 && (millis() - lastPumpStopMillis < pumpCooldownMillis)) {
      unsigned long remainingCooldown = (pumpCooldownMillis - (millis() - lastPumpStopMillis)) / 1000;
      Serial.print("Cooldown active, wait ");
      Serial.print(remainingCooldown);
      Serial.println(" seconds");
      Serial.println("=========================");
      return;
    }

    // Tanah kering - hitung durasi dengan fuzzy Mamdani
    float durationFloat = fuzzyMamdani(latestETc, soilPercent);
    int durationSec = round(durationFloat);
    durationSec = constrain(durationSec, 0, 50);

    Serial.println("Soil < 40 (Kering) - Calculating irrigation");
    Serial.print("ETc: ");
    Serial.println(latestETc);
    Serial.print("Duration: ");
    Serial.println(durationSec);
    Serial.println("=========================");

    // Simpan hasil fuzzy
    saveFuzzyResult(latestETc, soilPercent, durationSec);

    // Nyalakan pompa (startPump sudah handle Firebase pump_status)
    if (durationSec > 0) {
      startPump(durationSec, "NO_FUZZY_ETC");
    }
  } else {
    // Tanah lembap/basah - pastikan pompa mati
    Serial.println("Soil >= 40 (Lembap/Basah) - Pump OFF");

    digitalWrite(RELAY_PIN, PUMP_OFF);

    // Update pump_status ke false di Firebase
    if (Firebase.ready()) {
      if (Firebase.RTDB.setBool(&fbdo, "/system_control/pump_status", false)) {
        Serial.println("Pump status set to FALSE");
      }
    }
    Serial.println("=========================");
  }
}

// =====================================================
// SYSTEM CONTROL
// =====================================================
void checkSystemControl() {
  if (!Firebase.ready()) return;

  String mode = "MANUAL";

  if (Firebase.RTDB.getString(&fbdo, "/system_control/mode")) {
    mode = fbdo.stringData();
    mode.trim();
  }

  Serial.println("\n=== SYSTEM MODE ===");
  Serial.print("Mode: ");
  Serial.println(mode);
  Serial.println("===================");

  if (mode == "MANUAL") {
    handleManualPump();
  } 
  
  else if (mode == "ETC_FUZZY") {
    String scheduleKey = "";

    if (isScheduleNow(scheduleKey)) {
      if (scheduleKey != lastScheduleRunKey) {
        lastScheduleRunKey = scheduleKey;
        runEtcFuzzyIrrigation();
      }
    }
  } 
  
  else if (mode == "FUZZY_ONLY") {
    String scheduleKey = "";

    if (isScheduleNow(scheduleKey)) {
      if (scheduleKey != lastScheduleRunKey) {
        lastScheduleRunKey = scheduleKey;
        runFuzzyOnlyIrrigation();
      }
    }
  }
  
  else if (mode == "NO_FUZZY_ETC") {
    handleNoFuzzyEtc();
  }
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, PUMP_OFF);

  sensors.begin();
  sensors.setResolution(10);

  WiFiManager wm;
  wm.autoConnect("Smart_Drip");

  Serial.println("WiFi Connected");

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  waitForTimeSync();

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  Serial.println("System Ready");

  // Fetch forecast pertama kali saat boot
  Serial.println("\n[METEO] Initial forecast fetch...");
  delay(2000); // Tunggu koneksi stabil
  
  if (Firebase.ready()) {
    // Baca longitude dari Firebase
    if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/longitude")) {
      latestLongitude = fbdo.floatData();
    }
    
    // Baca latitude dari Firebase
    if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/latitude")) {
      latestLatitude = fbdo.floatData();
    }
  }
  
  forecastValid = fetchOpenMeteoForecast(latestLatitude, latestLongitude, forecastTmax, forecastTmin);
  
  if (forecastValid) {
    Serial.println("[METEO] Initial forecast success");
  } else {
    Serial.println("[METEO] Initial forecast failed, will retry later");
  }
}

// =====================================================
// LOOP
// =====================================================
void loop() {
  unsigned long nowMillis = millis();

  updatePump();

  if (lastSensorMillis == 0 || nowMillis - lastSensorMillis >= intervalSensor) {
    lastSensorMillis = nowMillis;

    readSensors();
    updateSensorLatest();
  }

  if (lastEtcMillis == 0 || nowMillis - lastEtcMillis >= intervalEtc) {
    lastEtcMillis = nowMillis;

    updateEtcCalculation();
  }

  if (lastControlMillis == 0 || nowMillis - lastControlMillis >= intervalControl) {
    lastControlMillis = nowMillis;

    checkSystemControl();
  }

  yield();
}