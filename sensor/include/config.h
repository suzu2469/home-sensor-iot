/**
 * config.h - SHT40プロジェクト設定ファイル
 */

#ifndef CONFIG_H
#define CONFIG_H

// WiFi認証情報（別ファイルで管理）
#include "credentials.h"

// ===========================================
// API設定
// ===========================================

// APIエンドポイント
#define API_HOST        "api.sensor.suzurin.me"
#define API_PORT        443
#define API_PATH        "/api/sensor"

// デバイスID（複数デバイス管理用）
#define DEVICE_ID       "esp32c6-sht40-001"

// API送信間隔（ミリ秒）- 測定間隔とは別に設定可能
#define API_SEND_INTERVAL_MS  60000  // 60秒

// API送信リトライ設定
#define API_RETRY_COUNT       3
#define API_RETRY_DELAY_MS    1000

// HTTPタイムアウト（ミリ秒）
#define HTTP_TIMEOUT_MS       10000

// ===========================================
// WiFi設定
// ===========================================

// WiFi接続タイムアウト（ミリ秒）
#define WIFI_CONNECT_TIMEOUT_MS  30000

// WiFi再接続間隔（ミリ秒）
#define WIFI_RECONNECT_INTERVAL_MS  5000

// ===========================================
// ハードウェア設定
// ===========================================

// I2Cピン（ESP32-C6用）
#define I2C_SDA_PIN     22
#define I2C_SCL_PIN     23

// I2C周波数（Hz）
// SHT40は Standard / Fast / Fast Mode Plus 対応
#define I2C_FREQUENCY   400000  // 400kHz (Fast Mode)

// ===========================================
// センサー設定
// ===========================================

// 測定間隔（ミリ秒）
#define MEASUREMENT_INTERVAL_MS  2000

// 測定精度モード
// HIGH_PRECISION:   高精度（測定時間: 約8.2ms）
// MEDIUM_PRECISION: 中精度（測定時間: 約4.5ms）
// LOW_PRECISION:    低精度（測定時間: 約1.6ms）
#define MEASUREMENT_PRECISION    HIGH_PRECISION

// ヒーター設定（結露対策用）
// HEATER_OFF:       ヒーターなし
// HEATER_HIGH_1S:   高出力 1秒
// HEATER_HIGH_100MS: 高出力 100ms
// HEATER_MED_1S:    中出力 1秒
// HEATER_MED_100MS: 中出力 100ms
// HEATER_LOW_1S:    低出力 1秒
// HEATER_LOW_100MS: 低出力 100ms
#define HEATER_MODE              HEATER_OFF

// ===========================================
// 快適度閾値設定
// ===========================================

// 温度（°C）
#define TEMP_COLD       18.0f
#define TEMP_COOL       22.0f
#define TEMP_COMFORTABLE_LOW  22.0f
#define TEMP_COMFORTABLE_HIGH 26.0f
#define TEMP_WARM       28.0f

// 湿度（%RH）
#define HUMIDITY_DRY    40.0f
#define HUMIDITY_COMFORTABLE_LOW  40.0f
#define HUMIDITY_COMFORTABLE_HIGH 60.0f
#define HUMIDITY_HUMID  70.0f

// ===========================================
// シリアル通信設定
// ===========================================

#define SERIAL_BAUD_RATE         115200

// ===========================================
// 出力フォーマット設定
// ===========================================

// JSON出力を有効にする（コメントアウトで人間可読形式）
// #define OUTPUT_JSON

// ===========================================
// デバッグ設定
// ===========================================

// デバッグ出力を有効にする
#define DEBUG_ENABLED

#ifdef DEBUG_ENABLED
    #define DEBUG_PRINT(x)    Serial.print(x)
    #define DEBUG_PRINTLN(x)  Serial.println(x)
    #define DEBUG_PRINTF(...) Serial.printf(__VA_ARGS__)
#else
    #define DEBUG_PRINT(x)
    #define DEBUG_PRINTLN(x)
    #define DEBUG_PRINTF(...)
#endif

#endif // CONFIG_H
