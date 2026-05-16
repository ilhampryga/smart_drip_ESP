#include <ESP8266WiFi.h>
#include <WiFiManager.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Firebase_ESP_Client.h>
#include <time.h>

const int sensorPin = A0;

#define ONE_WIRE_BUS D2
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

#define RELAY_PIN D5

#define PUMP_ON HIGH
#define PUMP_OFF LOW

#define API_KEY "AIzaSyCCoSzJ5qRmjgGY-5tHKq2AyUh6JFkMzdQ"
#define DATABASE_URL "https://smart-drip-iot-default-rtdb.firebaseio.com"

#define USER_EMAIL "smartdrip@gmail.com"
#define USER_PASSWORD "12345678"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 25200; // WIB GMT+7
const int daylightOffset_sec = 0;

//hasil kalibrasi sensor kelembapan tanah
const int SOIL_DRY_RAW = 802;
const int SOIL_WET_RAW = 319;

int soilRaw = 0;
float soilPercent = 0.0;
float currentTemp = 0.0;

float dailyTmax = -999.0;
float dailyTmin = 999.0;
int lastResetYday = -1;

// Simpan tanggal kemarin untuk logging yang benar
String previousDate = "";

float realtimeET0 = 0.0;
float realtimeETc = 0.0;
float correctedETc = 0.0;
float activeETc = 0.0;

float latestRa = 0.0;
float latestKc = 0.0;
int latestPlantAge = 30;
float latestLatitude = -6.9757558;
float latestLongitude = 107.5762;

// Data kemarin untuk baseline correction
float yesterdayETc = 0.0;
float yesterdayTmax = -999.0;
float yesterdayTmin = 999.0;
bool correctionDoneToday = false; // Flag: koreksi sudah dilakukan hari ini

const int START_HOUR = 0;
const int END_HOUR = 23;
const float TEMP_CORRECTION_THRESHOLD = 1.0; // °C

// Array untuk data suhu per jam
float sensorYesterdayTemp[24];
bool validYesterdayTemp[24];
float forecastHourlyTemp[24];
bool validForecastTemp[24];
float correctedHourlyTemp[24];

float correctedTmax = -999.0;
float correctedTmin = 999.0;

unsigned long lastSensorMillis = 0;
const unsigned long intervalSensor = 3000;

unsigned long lastEtcMillis = 0;
const unsigned long intervalEtc = 60000;
  
unsigned long lastControlMillis = 0;
const unsigned long intervalControl = 3000;

int lastSavedHour = -1;
int hourlyDataCounter = 0; // Counter untuk data_001, data_002, dst
String lastHistoryDate = ""; // Track tanggal untuk reset counter
int lastEtcHistoryHour = -1;

String lastScheduleRunKey = "";

unsigned long lastPumpStopMillis = 0;
const unsigned long pumpCooldownMillis = 60000; // 60 detik cooldown

bool pumpRunning = false;
unsigned long pumpStartMillis = 0;
unsigned long pumpDurationMillis = 0;

int runningDurationSec = 0;
int runningWaterVolume = 0;

String runningMode = "";
String pumpStartTime = "";

// State khusus mode NO_ETC_FUZZY threshold
bool thresholdPumpRunning = false;
unsigned long thresholdPumpStartMillis = 0;
String thresholdPumpStartTime = "";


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

String getYesterdayDateString() {
  time_t now = time(nullptr);
  
  if (now < 100000) {
    return "";
  }
  
  time_t yesterday = now - 86400; // 24 jam
  struct tm timeinfo;
  localtime_r(&yesterday, &timeinfo);
  
  char dateBuffer[12];
  strftime(dateBuffer, sizeof(dateBuffer), "%Y-%m-%d", &timeinfo);
  
  return String(dateBuffer);
}

String getCurrentHHMM() {
  struct tm timeinfo;

  if (!getTimeInfo(timeinfo)) {
    return "00:00";
  }

  return twoDigits(timeinfo.tm_hour) + ":" + twoDigits(timeinfo.tm_min);
}

void waitForTimeSync() {

  unsigned long startMillis = millis();

  while (time(nullptr) < 100000 && millis() - startMillis < 15000) {
    delay(500);
  }


  if (time(nullptr) >= 100000) {
  } else {
  }
}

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

bool fetchOpenMeteoHourlyForecast(float latitude, float longitude) {
  WiFiClient client;
  HTTPClient http;

  // Reset array
  for (int i = 0; i < 24; i++) {
    forecastHourlyTemp[i] = 0.0;
    validForecastTemp[i] = false;
  }

  String url = "http://api.open-meteo.com/v1/forecast?latitude=";
  url += String(latitude, 6);
  url += "&longitude=";
  url += String(longitude, 6);
  url += "&hourly=temperature_2m&forecast_days=1&timezone=Asia%2FJakarta";


  http.begin(client, url);
  http.setTimeout(15000); // 15 detik timeout

  int httpCode = http.GET();

  if (httpCode == HTTP_CODE_OK) {
    String payload = http.getString();

    DynamicJsonDocument doc(4096); // Lebih besar untuk data hourly
    DeserializationError error = deserializeJson(doc, payload);

    if (error) {
      http.end();
      return false;
    }

    if (doc.containsKey("hourly")) {
      JsonObject hourly = doc["hourly"];
      
      if (hourly.containsKey("temperature_2m")) {
        JsonArray tempArray = hourly["temperature_2m"];

        int count = min((int)tempArray.size(), 24);
        for (int i = 0; i < count; i++) {
          forecastHourlyTemp[i] = tempArray[i];
          validForecastTemp[i] = true;
        }


        http.end();
        return true;
      }
    }

    http.end();
    return false;

  } else {
    http.end();
    return false;
  }
}

bool loadYesterdayHourlyTemperature(String yesterdayDate) {
  if (!Firebase.ready()) return false;


  // Reset array
  for (int i = 0; i < 24; i++) {
    sensorYesterdayTemp[i] = 0.0;
    validYesterdayTemp[i] = false;
  }

  int loadedCount = 0;

  for (int hour = 0; hour < 24; hour++) {
    String hourKey = "h_";
    if (hour < 10) {
      hourKey += "0" + String(hour);
    } else {
      hourKey += String(hour);
    }

    String path = "/sensor_data/hourly/" + yesterdayDate + "/" + hourKey + "/temperature";

    if (Firebase.RTDB.getFloat(&fbdo, path.c_str())) {
      float temp = fbdo.floatData();
      if (temp > -50 && temp < 100) {
        sensorYesterdayTemp[hour] = temp;
        validYesterdayTemp[hour] = true;
        loadedCount++;
      }
    }
  }


  return (loadedCount > 0);
}

void saveCorrectionFallback(String source) {
  if (!Firebase.ready()) return;


  FirebaseJson corrJson;
  corrJson.set("corrected_etc", correctedETc);
  corrJson.set("active_etc", activeETc);
  corrJson.set("correction_date", getDateString());
  corrJson.set("correction_method", "fallback");
  corrJson.set("source", source);
  corrJson.set("threshold", TEMP_CORRECTION_THRESHOLD);
  corrJson.set("start_hour", START_HOUR);
  corrJson.set("end_hour", END_HOUR);
  
  // Tambahkan data opsional jika tersedia
  if (correctedTmax > -999.0) {
    corrJson.set("corrected_tmax", correctedTmax);
  }
  if (correctedTmin < 999.0) {
    corrJson.set("corrected_tmin", correctedTmin);
  }
  
  corrJson.set("timestamp", getTimestamp());

  Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/corrected", &corrJson);
}

void calculateSelectiveCorrectedETc(String yesterdayDate) {

  // Validasi data kemarin tersedia
  if (yesterdayETc <= 0 || yesterdayTmax <= yesterdayTmin) {
    correctedETc = realtimeETc > 0 ? realtimeETc : 4.0;
    activeETc = correctedETc;
    correctionDoneToday = true;
    saveCorrectionFallback("fallback_invalid_yesterday_data");
    return;
  }

  int plantAge = 71;
  float latitude = -6.9757558;
  float longitude = 107.5762;

  if (Firebase.ready()) {
    if (Firebase.RTDB.getInt(&fbdo, "/plant_config/latest/plant_age")) {
      plantAge = fbdo.intData();
    }
    if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/latitude")) {
      latitude = fbdo.floatData();
    }
    if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/longitude")) {
      longitude = fbdo.floatData();
    }
  }

  latestPlantAge = plantAge;
  latestLatitude = latitude;
  latestLongitude = longitude;

  // Hitung Ra dan Kc untuk hari ini
  struct tm timeinfo;
  if (getTimeInfo(timeinfo)) {
    int currentMonth = timeinfo.tm_mon + 1;
    latestRa = getRa(latitude, currentMonth);
    latestKc = getKc(plantAge);
  }


  // Fetch hourly forecast untuk hari ini
  bool hourlyForecastValid = fetchOpenMeteoHourlyForecast(latitude, longitude);

  if (!hourlyForecastValid) {
    correctedETc = yesterdayETc;
    activeETc = correctedETc;
    correctionDoneToday = true;
    saveCorrectionFallback("fallback_hourly_forecast_failed");
    return;
  }

  // Load suhu per jam kemarin
  bool yesterdayDataLoaded = loadYesterdayHourlyTemperature(yesterdayDate);

  if (!yesterdayDataLoaded) {
    correctedETc = yesterdayETc;
    activeETc = correctedETc;
    correctionDoneToday = true;
    saveCorrectionFallback("fallback_yesterday_hourly_not_available");
    return;
  }

  // Koreksi selektif per jam
  int validHourCount = 0;
  int correctedHourCount = 0;

  correctedTmax = -999.0;
  correctedTmin = 999.0;

  FirebaseJson hourlyCorrectionJson;
  bool hasHourlyCorrectionLog = false;

  for (int hour = START_HOUR; hour <= END_HOUR; hour++) {
    if (validYesterdayTemp[hour] && validForecastTemp[hour]) {
      float sensorTemp = sensorYesterdayTemp[hour];
      float forecastTemp = forecastHourlyTemp[hour];
      float deltaTemp = abs(forecastTemp - sensorTemp);

      bool corrected = false;
      float usedTemp = sensorTemp;

      if (deltaTemp >= TEMP_CORRECTION_THRESHOLD) {
        usedTemp = forecastTemp;
        corrected = true;
        correctedHourCount++;
      }

      correctedHourlyTemp[hour] = usedTemp;
      validHourCount++;

      // Update Tmax dan Tmin
      if (usedTemp > correctedTmax) correctedTmax = usedTemp;
      if (usedTemp < correctedTmin) correctedTmin = usedTemp;

      String hourKey = "h_";
      if (hour < 10) hourKey += "0";
      hourKey += String(hour);

      hourlyCorrectionJson.set(hourKey + "/hour", hour);
      hourlyCorrectionJson.set(hourKey + "/sensor_yesterday_temp", sensorTemp);
      hourlyCorrectionJson.set(hourKey + "/open_meteo_temp", forecastTemp);
      hourlyCorrectionJson.set(hourKey + "/delta_temp", deltaTemp);
      hourlyCorrectionJson.set(hourKey + "/used_temp", usedTemp);
      hourlyCorrectionJson.set(hourKey + "/corrected", corrected);
      hasHourlyCorrectionLog = true;
    }
  }

  if (Firebase.ready() && hasHourlyCorrectionLog) {
    String hourlyPath = "/etc_calculation/hourly_correction/" + getDateString();
    Firebase.RTDB.setJSON(&fbdo, hourlyPath.c_str(), &hourlyCorrectionJson);
  }


  // Validasi data cukup
  if (validHourCount < 6) {
    correctedETc = yesterdayETc;
    activeETc = correctedETc;
    correctionDoneToday = true;
    saveCorrectionFallback("fallback_not_enough_valid_hourly_data");
    return;
  }

  // Hitung ETc dari correctedTmax dan correctedTmin

  float correctedET0 = 0.0;
  if (calculateETC(correctedTmax, correctedTmin, latestRa, latestKc, correctedET0, correctedETc)) {
  } else {
    correctedETc = yesterdayETc;
    activeETc = correctedETc;
    correctionDoneToday = true;
    saveCorrectionFallback("fallback_calculate_etc_failed");
    return;
  }

  // Set activeETc
  activeETc = correctedETc;


  // Simpan hasil ke Firebase
  if (Firebase.ready()) {
    FirebaseJson corrJson;
    corrJson.set("corrected_etc", correctedETc);
    corrJson.set("active_etc", activeETc);
    corrJson.set("corrected_tmax", correctedTmax);
    corrJson.set("corrected_tmin", correctedTmin);
    corrJson.set("correction_date", getDateString());
    corrJson.set("correction_method", "selective_hourly_temperature");
    corrJson.set("threshold", TEMP_CORRECTION_THRESHOLD);
    corrJson.set("start_hour", START_HOUR);
    corrJson.set("end_hour", END_HOUR);
    corrJson.set("valid_hour_count", validHourCount);
    corrJson.set("corrected_hour_count", correctedHourCount);
    corrJson.set("timestamp", getTimestamp());

    Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/corrected", &corrJson);
  }

  correctionDoneToday = true;
}

void readSensors() {
  soilRaw = analogRead(sensorPin);
  soilPercent = convertSoilRawToPercent(soilRaw);

  sensors.requestTemperatures();
  float tempRead = sensors.getTempCByIndex(0);

  
  if (tempRead > -50 && tempRead < 100) {
    currentTemp = tempRead;

    struct tm timeinfo;

    if (getTimeInfo(timeinfo)) {
      if (timeinfo.tm_yday != lastResetYday && lastResetYday != -1) {

        String yesterdayDate = previousDate;
        if (yesterdayDate == "") {
          yesterdayDate = getDateString();
        }

        if (realtimeETc > 0 && dailyTmax > dailyTmin) {
          yesterdayETc = realtimeETc;
          yesterdayTmax = dailyTmax;
          yesterdayTmin = dailyTmin;

          if (Firebase.ready()) {
            FirebaseJson yesterdayJson;
            yesterdayJson.set("etc_value", yesterdayETc);
            yesterdayJson.set("tmax", yesterdayTmax);
            yesterdayJson.set("tmin", yesterdayTmin);
            yesterdayJson.set("date", yesterdayDate); 
            yesterdayJson.set("timestamp", getTimestamp());

            if (Firebase.RTDB.setJSON(&fbdo, "/etc_calculation/yesterday", &yesterdayJson)) {
            }
          } else {
          }

        }

        calculateSelectiveCorrectedETc(yesterdayDate);

        lastResetYday = timeinfo.tm_yday;
        dailyTmax = currentTemp;
        dailyTmin = currentTemp;
        
      } else {
        // Update Tmax/Tmin sepanjang hari
        if (currentTemp > dailyTmax) dailyTmax = currentTemp;
        if (currentTemp < dailyTmin) dailyTmin = currentTemp;
      }

      previousDate = getDateString();
    }
  }





}

void updateSensorLatest() {
  if (!Firebase.ready()) return;

  struct tm timeinfo;
  if (!getTimeInfo(timeinfo)) return;

  int currentHour = timeinfo.tm_hour;

  FirebaseJson json;
  json.set("soil_moisture", soilPercent);
  json.set("temperature", currentTemp);
  json.set("hour", currentHour);
  json.set("timestamp", getTimestamp());

  // Update latest
  if (Firebase.RTDB.setJSON(&fbdo, "/sensor_data/latest", &json)) {
  } else {
  }

  // History & Daily log & Hourly - simpan setiap jam
  if (timeinfo.tm_min == 0 && timeinfo.tm_hour != lastSavedHour) {
    lastSavedHour = timeinfo.tm_hour;

    String dateStr = getDateString();

    // Reset counter jika ganti hari
    if (dateStr != lastHistoryDate) {
      lastHistoryDate = dateStr;
      hourlyDataCounter = 0;
    }

    hourlyDataCounter++;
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
    } else {
    }

    // Simpan ke daily_log dengan push key
    String dailyLogPath = "/sensor_data/daily_log/" + dateStr;
    if (Firebase.RTDB.pushJSON(&fbdo, dailyLogPath.c_str(), &json)) {
    } else {
    }

    // Simpan ke hourly dengan key h_HH
    String hourKey = "h_";
    if (currentHour < 10) {
      hourKey += "0" + String(currentHour);
    } else {
      hourKey += String(currentHour);
    }

    String hourlyPath = "/sensor_data/hourly/" + dateStr + "/" + hourKey;
    if (Firebase.RTDB.setJSON(&fbdo, hourlyPath.c_str(), &json)) {
    } else {
    }
  }
}

void updateEtcCalculation() {
  if (!Firebase.ready()) return;

  struct tm timeinfo;

  if (!getTimeInfo(timeinfo)) {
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
    realtimeET0 = eto;
    realtimeETc = etc;
  }

  if (activeETc <= 0) {
    activeETc = realtimeETc;
  }

  FirebaseJson json;
  json.set("eto_value", realtimeET0);
  json.set("etc_value", realtimeETc);
  json.set("active_etc", activeETc);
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
  } else {
  }

  if (timeinfo.tm_min == 0 && timeinfo.tm_hour != lastEtcHistoryHour) {
    lastEtcHistoryHour = timeinfo.tm_hour;

    if (Firebase.RTDB.pushJSON(&fbdo, "/etc_calculation/history", &json)) {
    } else {
    }
  }

}

void saveFuzzyResult(float etcValue, float soilValue, int durationSec) {
  if (!Firebase.ready()) return;

  FirebaseJson json;
  json.set("etc_value", etcValue);
  json.set("soil_moisture", soilValue);
  json.set("output_duration", durationSec);
  json.set("timestamp", getTimestamp());

  if (Firebase.RTDB.setJSON(&fbdo, "/fuzzy_result/latest", &json)) {
  } else {
  }

  if (Firebase.RTDB.pushJSON(&fbdo, "/fuzzy_result/history", &json)) {
  } else {
  }
}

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
  } else {
  }

  // Simpan ke history dengan struktur: /irrigation_log/history/{tanggal}/{pushKey}
  String dateStr = getDateString();
  String historyPath = "/irrigation_log/history/" + dateStr;

  if (Firebase.RTDB.pushJSON(&fbdo, historyPath.c_str(), &json)) {
  } else {
  }
}

void startPump(int durationSec, String mode) {
  if (pumpRunning) {
    return;
  }

  if (durationSec <= 0) {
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


}

void updatePump() {
  if (!pumpRunning) return;

  if (millis() - pumpStartMillis >= pumpDurationMillis) {
    digitalWrite(RELAY_PIN, PUMP_OFF);
    pumpRunning = false;

    // Catat waktu pompa berhenti untuk cooldown
    lastPumpStopMillis = millis();
    String endTime = getTimestamp();
    saveIrrigationLog(runningMode, pumpStartTime, endTime, runningDurationSec, runningWaterVolume);

  }
}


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

void runEtcFuzzyIrrigation() {
  if (pumpRunning) return;

  float durationFloat = fuzzyMamdani(activeETc, soilPercent);
  int durationSec = round(durationFloat);

  durationSec = constrain(durationSec, 0, 50);




  saveFuzzyResult(activeETc, soilPercent, durationSec);

  if (durationSec > 0) {
    startPump(durationSec, "ETC_FUZZY");
  }
}

void startThresholdPump() {
  digitalWrite(RELAY_PIN, PUMP_ON);
  thresholdPumpRunning = true;
  thresholdPumpStartMillis = millis();
  thresholdPumpStartTime = getTimestamp();

}

void stopThresholdPump(String stopReason) {
  digitalWrite(RELAY_PIN, PUMP_OFF);

  if (!thresholdPumpRunning) {
    return;
  }

  thresholdPumpRunning = false;
  lastPumpStopMillis = millis();

  String endTime = getTimestamp();
  unsigned long durationMs = millis() - thresholdPumpStartMillis;
  int durationSec = durationMs / 1000;

  if (durationSec <= 0) {
    durationSec = 1;
  }

  int waterVolume = durationSec * getFlowRate();

  if (Firebase.ready()) {
    FirebaseJson json;
    json.set("duration", durationSec);
    json.set("start_time", thresholdPumpStartTime);
    json.set("end_time", endTime);
    json.set("mode", "NO_ETC_FUZZY");
    json.set("water_volume", waterVolume);
    json.set("threshold_min", 60);
    json.set("final_soil_moisture", soilPercent);
    json.set("stop_reason", stopReason);

    if (Firebase.RTDB.setJSON(&fbdo, "/irrigation_log/latest", &json)) {
    } else {
    }

    String dateStr = getDateString();
    String historyPath = "/irrigation_log/history/" + dateStr;

    if (Firebase.RTDB.pushJSON(&fbdo, historyPath.c_str(), &json)) {
    } else {
    }
  }

}

void handleNoFuzzyEtc() {

  if (pumpRunning) {
    return;
  }

  if (soilPercent <= 60) {
    if (!thresholdPumpRunning) {
      startThresholdPump();
    } else {
      digitalWrite(RELAY_PIN, PUMP_ON);
    }
  } else if (soilPercent >= 70) {
    if (thresholdPumpRunning) {
      stopThresholdPump("soil_reached_70_percent");
    } else {
      digitalWrite(RELAY_PIN, PUMP_OFF);
    }
  } else {
    if (thresholdPumpRunning) {
    } else {
    }
  }

}

void checkSystemControl() {
  if (!Firebase.ready()) return;

  bool systemStandby = false;
  String mode = "ETC_FUZZY";

  if (Firebase.RTDB.getBool(&fbdo, "/system_control/pump_status")) {
    systemStandby = fbdo.boolData();
  }

  if (Firebase.RTDB.getString(&fbdo, "/system_control/mode")) {
    mode = fbdo.stringData();
    mode.trim();
  }


  // pump_status adalah status standby sistem, bukan status relay aktual.
  // Jika standby OFF, semua eksekusi pompa dihentikan.
  if (!systemStandby) {
    if (thresholdPumpRunning) {
      stopThresholdPump("standby_off");
    }

    if (pumpRunning) {
      digitalWrite(RELAY_PIN, PUMP_OFF);
      pumpRunning = false;
      lastPumpStopMillis = millis();

      String endTime = getTimestamp();
      saveIrrigationLog(runningMode + "_STOPPED_BY_STANDBY", pumpStartTime, endTime, runningDurationSec, runningWaterVolume);
    }

    digitalWrite(RELAY_PIN, PUMP_OFF);
    return;
  }

  if (mode == "ETC_FUZZY") {
    // Pastikan mode threshold tidak masih aktif ketika pindah ke ETC_FUZZY.
    if (thresholdPumpRunning) {
      stopThresholdPump("mode_changed_to_etc_fuzzy");
    }

    String scheduleKey = "";

    if (isScheduleNow(scheduleKey)) {
      if (scheduleKey != lastScheduleRunKey) {
        lastScheduleRunKey = scheduleKey;
        runEtcFuzzyIrrigation();
      }
    }
  }

  else if (mode == "NO_ETC_FUZZY" || mode == "NO_FUZZY_ETC") {
    handleNoFuzzyEtc();
  }

  else {
    if (thresholdPumpRunning) {
      stopThresholdPump("unknown_mode");
    }

    digitalWrite(RELAY_PIN, PUMP_OFF);
  }
}


void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, PUMP_OFF);

  sensors.begin();
  sensors.setResolution(10);

  WiFiManager wm;
  wm.autoConnect("Smart_Drip");


  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  waitForTimeSync();

  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  auth.user.email = USER_EMAIL;
  auth.user.password = USER_PASSWORD;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);



  delay(2000);

  String todayDate = "";
  
  if (Firebase.ready()) {
    // Dapatkan tanggal hari ini
    struct tm timeinfo;
    if (getTimeInfo(timeinfo)) {
      todayDate = getDateString();
    }

    // Baca longitude & latitude
    if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/longitude")) {
      latestLongitude = fbdo.floatData();
    }
    
    if (Firebase.RTDB.getFloat(&fbdo, "/plant_config/latest/latitude")) {
      latestLatitude = fbdo.floatData();
    }

    // Baca ETc kemarin (selalu valid untuk koreksi)
    if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/yesterday/etc_value")) {
      yesterdayETc = fbdo.floatData();
    }

    // Baca Tmax/Tmin kemarin (selalu valid untuk koreksi)
    if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/yesterday/tmax")) {
      yesterdayTmax = fbdo.floatData();
    }

    if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/yesterday/tmin")) {
      yesterdayTmin = fbdo.floatData();
    }

    // Baca activeETc terakhir HANYA jika correction_date = hari ini
    String correctionDate = "";
    if (Firebase.RTDB.getString(&fbdo, "/etc_calculation/corrected/correction_date")) {
      correctionDate = fbdo.stringData();
    }

    if (correctionDate == todayDate) {
      // Koreksi sudah dilakukan hari ini, gunakan activeETc yang ada
      if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/corrected/active_etc")) {
        activeETc = fbdo.floatData();
        correctionDoneToday = true;
      }
    } else {
      // Koreksi belum dilakukan hari ini atau data lama
      activeETc = 0.0;
      correctionDoneToday = false;
    }

    // Restore Tmax/Tmin hari ini HANYA jika calculation_date = hari ini
    String calculationDate = "";
    if (Firebase.RTDB.getString(&fbdo, "/etc_calculation/latest/calculation_date")) {
      calculationDate = fbdo.stringData();
    }

    if (calculationDate == todayDate) {
      // Data hari ini, restore Tmax/Tmin
      if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/latest/tmax")) {
        float savedTmax = fbdo.floatData();
        if (savedTmax > dailyTmax && savedTmax < 100) {
          dailyTmax = savedTmax;
        }
      }

      if (Firebase.RTDB.getFloat(&fbdo, "/etc_calculation/latest/tmin")) {
        float savedTmin = fbdo.floatData();
        if (savedTmin < dailyTmin && savedTmin > -50) {
          dailyTmin = savedTmin;
        }
      }
    } else {
    }
  }


  // Inisialisasi lastResetYday dengan hari ini untuk mencegah deteksi ganti hari palsu
  struct tm timeinfo;
  if (getTimeInfo(timeinfo)) {
    lastResetYday = timeinfo.tm_yday;
    previousDate = getDateString();
  }

  // Jalankan koreksi selektif jika belum dilakukan hari ini
  if (!correctionDoneToday && yesterdayETc > 0) {
    
    // Dapatkan tanggal kemarin yang benar
    String yesterdayDate = getYesterdayDateString();
    
    if (yesterdayDate != "") {
      calculateSelectiveCorrectedETc(yesterdayDate);
    } else {
      correctedETc = yesterdayETc;
      activeETc = correctedETc;
      correctionDoneToday = true;
      saveCorrectionFallback("fallback_invalid_yesterday_date");
    }
  } else if (activeETc <= 0) {
    // Jika activeETc belum diset sama sekali, gunakan fallback
    if (yesterdayETc > 0) {
      activeETc = yesterdayETc;
    } else {
      activeETc = 4.0; // Default fallback
    }
    correctedETc = activeETc;
    correctionDoneToday = true;
    saveCorrectionFallback("fallback_no_yesterday_data");
  }

}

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
