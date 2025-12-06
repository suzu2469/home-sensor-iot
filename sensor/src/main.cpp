/**
 * ESP32-C6 + SHT40 温湿度センサー + Cloudflare Workers送信
 *
 * 配線:
 *   ESP32-C6    SHT40
 *   --------    -----
 *   3V3     ->  VIN
 *   GND     ->  GND
 *   GPIO22  ->  SDA
 *   GPIO23  ->  SCL
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <SensirionI2cSht4x.h>
#include "config.h"

// SHT40センサーインスタンス
SensirionI2cSht4x sht4x;

// センサーデータ構造体
struct SensorData {
    float temperature;      // °C
    float humidity;         // %RH
    unsigned long timestamp; // ms since boot
    bool valid;
};

// グローバル変数
char errorMessage[256];
unsigned long lastMeasurement = 0;
unsigned long lastApiSend = 0;
uint32_t measurementCount = 0;
uint32_t apiSendCount = 0;
uint32_t apiErrorCount = 0;

// 最新のセンサーデータを保持
SensorData latestData = {0, 0, 0, false};

// 関数プロトタイプ
bool initWiFi();
bool initSensor();
bool readSensorData(SensorData& data);
bool sendToApi(const SensorData& data);
void printDataHuman(const SensorData& data);
const char* getComfortLevel(float temp, float humidity);
const char* getTemperatureLevel(float temp);
const char* getHumidityLevel(float humidity);
void printStartupInfo();
void checkWiFiConnection();

void setup() {
    // シリアル通信初期化
    Serial.begin(SERIAL_BAUD_RATE);

    // USB CDC安定化待ち
    delay(2000);

    printStartupInfo();

    // WiFi初期化
    if (!initWiFi()) {
        Serial.println("WARNING: WiFi connection failed. Will retry in loop.");
    }

    // I2C初期化
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(I2C_FREQUENCY);
    DEBUG_PRINTF("I2C initialized: SDA=GPIO%d, SCL=GPIO%d, Freq=%dHz\n",
                 I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQUENCY);

    // センサー初期化
    if (!initSensor()) {
        Serial.println("ERROR: Sensor initialization failed!");
        Serial.println("Please check wiring and restart.");
        while (1) {
            delay(1000);
        }
    }

    Serial.println();
    Serial.println("Setup complete. Starting measurements...");
    Serial.println("========================================");
    Serial.println();
}

void loop() {
    // WiFi接続チェック
    checkWiFiConnection();

    // 測定間隔チェック
    if (millis() - lastMeasurement >= MEASUREMENT_INTERVAL_MS) {
        // センサーデータ読み取り
        SensorData data;
        if (readSensorData(data)) {
            measurementCount++;
            latestData = data;
            printDataHuman(data);
        }
        lastMeasurement = millis();
    }

    // API送信間隔チェック
    if (latestData.valid && (millis() - lastApiSend >= API_SEND_INTERVAL_MS)) {
        if (WiFi.status() == WL_CONNECTED) {
            if (sendToApi(latestData)) {
                apiSendCount++;
                DEBUG_PRINTF("API send success (total: %lu)\n", apiSendCount);
            } else {
                apiErrorCount++;
                DEBUG_PRINTF("API send failed (errors: %lu)\n", apiErrorCount);
            }
        } else {
            DEBUG_PRINTLN("WiFi not connected, skipping API send");
        }
        lastApiSend = millis();
    }

    delay(10);
}

/**
 * WiFi初期化・接続
 */
bool initWiFi() {
    Serial.println("Connecting to WiFi...");
    Serial.printf("  SSID: %s\n", WIFI_SSID);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long startTime = millis();
    while (WiFi.status() != WL_CONNECTED) {
        if (millis() - startTime > WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println("WiFi connection timeout!");
            return false;
        }
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.println("WiFi connected!");
    Serial.printf("  IP Address: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("  RSSI: %d dBm\n", WiFi.RSSI());

    return true;
}

/**
 * WiFi接続チェック・再接続
 */
void checkWiFiConnection() {
    static unsigned long lastReconnectAttempt = 0;

    if (WiFi.status() != WL_CONNECTED) {
        if (millis() - lastReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS) {
            DEBUG_PRINTLN("WiFi disconnected. Attempting to reconnect...");
            WiFi.disconnect();
            WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
            lastReconnectAttempt = millis();
        }
    }
}

/**
 * センサー初期化
 */
bool initSensor() {
    uint16_t error;

    // SHT4xライブラリ初期化
    sht4x.begin(Wire, SHT40_I2C_ADDR_44);

    // ソフトリセット
    error = sht4x.softReset();
    if (error) {
        DEBUG_PRINT("softReset failed: ");
        errorToString(error, errorMessage, sizeof(errorMessage));
        DEBUG_PRINTLN(errorMessage);
    }
    delay(10);

    // シリアル番号取得・表示
    uint32_t serialNumber;
    error = sht4x.serialNumber(serialNumber);
    if (error) {
        Serial.println("ERROR: Could not get serial number. Is sensor connected?");
        errorToString(error, errorMessage, sizeof(errorMessage));
        Serial.println(errorMessage);
        return false;
    }
    Serial.printf("Sensor Serial: 0x%08X\n", serialNumber);
    Serial.println("Sensor initialized successfully!");

    return true;
}

/**
 * センサーデータ読み取り
 */
bool readSensorData(SensorData& data) {
    uint16_t error;
    float temp, hum;

    error = sht4x.measureHighPrecision(temp, hum);

    if (error) {
        DEBUG_PRINT("measureHighPrecision failed: ");
        errorToString(error, errorMessage, sizeof(errorMessage));
        DEBUG_PRINTLN(errorMessage);
        data.valid = false;
        return false;
    }

    data.temperature = temp;
    data.humidity = hum;
    data.timestamp = millis();
    data.valid = true;

    return true;
}

/**
 * APIにデータ送信
 */
bool sendToApi(const SensorData& data) {
    WiFiClientSecure client;
    HTTPClient http;

    // SSL証明書検証をスキップ（本番環境では適切な証明書検証を推奨）
    client.setInsecure();

    String url = String("https://") + API_HOST + API_PATH;
    DEBUG_PRINTF("Sending to: %s\n", url.c_str());

    for (int retry = 0; retry < API_RETRY_COUNT; retry++) {
        if (retry > 0) {
            DEBUG_PRINTF("Retry %d/%d\n", retry, API_RETRY_COUNT - 1);
            delay(API_RETRY_DELAY_MS);
        }

        http.begin(client, url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(HTTP_TIMEOUT_MS);

        // JSONペイロード作成
        String payload = String("{") +
            "\"temperature\":" + String(data.temperature, 2) + "," +
            "\"humidity\":" + String(data.humidity, 2) + "," +
            "\"device_id\":\"" + DEVICE_ID + "\"" +
        "}";

        DEBUG_PRINTF("Payload: %s\n", payload.c_str());

        int httpCode = http.POST(payload);

        if (httpCode > 0) {
            DEBUG_PRINTF("HTTP Response: %d\n", httpCode);

            if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_CREATED) {
                String response = http.getString();
                DEBUG_PRINTF("Response: %s\n", response.c_str());
                http.end();
                return true;
            }
        } else {
            DEBUG_PRINTF("HTTP Error: %s\n", http.errorToString(httpCode).c_str());
        }

        http.end();
    }

    return false;
}

/**
 * 人間が読みやすい形式で出力
 */
void printDataHuman(const SensorData& data) {
    unsigned long elapsed = data.timestamp / 1000;
    unsigned long h = elapsed / 3600;
    unsigned long m = (elapsed % 3600) / 60;
    unsigned long s = elapsed % 60;

    Serial.printf("#%04lu [%02lu:%02lu:%02lu] ", measurementCount, h, m, s);
    Serial.printf("Temp: %5.2f C [%s] | ", data.temperature, getTemperatureLevel(data.temperature));
    Serial.printf("Hum: %5.2f %% [%s] | ", data.humidity, getHumidityLevel(data.humidity));
    Serial.printf("[%s]", getComfortLevel(data.temperature, data.humidity));

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf(" | WiFi: %d dBm", WiFi.RSSI());
    } else {
        Serial.print(" | WiFi: disconnected");
    }
    Serial.println();
}

/**
 * 温度レベル評価
 */
const char* getTemperatureLevel(float temp) {
    if (temp < TEMP_COLD) return "COLD";
    if (temp < TEMP_COOL) return "COOL";
    if (temp <= TEMP_COMFORTABLE_HIGH) return "COMFORTABLE";
    if (temp < TEMP_WARM) return "WARM";
    return "HOT";
}

/**
 * 湿度レベル評価
 */
const char* getHumidityLevel(float humidity) {
    if (humidity < HUMIDITY_DRY) return "DRY";
    if (humidity <= HUMIDITY_COMFORTABLE_HIGH) return "COMFORTABLE";
    if (humidity < HUMIDITY_HUMID) return "HUMID";
    return "VERY_HUMID";
}

/**
 * 総合快適度評価
 */
const char* getComfortLevel(float temp, float humidity) {
    bool tempOK = (temp >= TEMP_COMFORTABLE_LOW && temp <= TEMP_COMFORTABLE_HIGH);
    bool humOK = (humidity >= HUMIDITY_COMFORTABLE_LOW && humidity <= HUMIDITY_COMFORTABLE_HIGH);

    if (tempOK && humOK) return "COMFORTABLE";
    if (tempOK || humOK) return "MODERATE";
    return "UNCOMFORTABLE";
}

/**
 * 起動時情報表示
 */
void printStartupInfo() {
    Serial.println();
    Serial.println("========================================");
    Serial.println("  ESP32-C6 + SHT40 Environment Monitor");
    Serial.println("     with Cloudflare Workers Upload");
    Serial.println("========================================");
    Serial.println();
    Serial.println("Hardware Configuration:");
    Serial.printf("  - MCU: ESP32-C6\n");
    Serial.printf("  - Sensor: SHT40 (Temp/Humidity)\n");
    Serial.printf("  - I2C SDA: GPIO%d\n", I2C_SDA_PIN);
    Serial.printf("  - I2C SCL: GPIO%d\n", I2C_SCL_PIN);
    Serial.println();
    Serial.println("Network Configuration:");
    Serial.printf("  - API Host: %s\n", API_HOST);
    Serial.printf("  - Device ID: %s\n", DEVICE_ID);
    Serial.printf("  - Send Interval: %d ms\n", API_SEND_INTERVAL_MS);
    Serial.println();
    Serial.println("Initializing...");
    Serial.println();
}
