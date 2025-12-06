# ESP32-C6 + SHT40 温湿度センサープロジェクト

## 概要

ESP32-C6マイクロコントローラーとSensirion SHT40温湿度センサーを使用した環境モニタリングプロジェクトです。

## ハードウェア

### 使用部品

| 部品 | 型番 | 備考 |
|------|------|------|
| マイコン | ESP32-C6-DevKitC-1 | または互換ボード |
| センサー | Sensirion SHT40 | ブレイクアウトボード推奨 |

### 配線図

```
ESP32-C6-DevKitC-1              SHT40 Breakout
┌──────────────┐                ┌──────────────┐
│              │                │              │
│         3V3  ├────────────────┤ VIN          │
│              │                │              │
│         GND  ├────────────────┤ GND          │
│              │                │              │
│       GPIO6  ├────────────────┤ SDA          │
│       (SDA)  │                │              │
│              │                │              │
│       GPIO7  ├────────────────┤ SCL          │
│       (SCL)  │                │              │
│              │                │              │
└──────────────┘                └──────────────┘
```

## SHT40 仕様

| 項目 | 仕様 |
|------|------|
| 電源電圧 | 1.08V〜3.6V |
| I2Cアドレス | 0x44 |
| 温度精度 | ±0.2°C（typ） |
| 湿度精度 | ±1.8%RH（typ） |
| 温度範囲 | -40°C〜125°C |
| 湿度範囲 | 0〜100%RH |
| 消費電流 | 0.6µA（1Hz測定時） |

## ソフトウェア

### 必要環境

- PlatformIO IDE（VSCode拡張推奨）
- ESP32プラットフォーム

### ファイル構成

```
esp32c6-sht40/
├── platformio.ini          # PlatformIO設定
├── include/
│   └── config.h           # プロジェクト設定
├── src/
│   ├── main.cpp           # フル機能版
│   ├── main_simple.cpp    # シンプル版（初心者向け）
│   └── main_heater.cpp    # ヒーター機能付き版
└── README.md
```

### 使用方法

1. **シンプル版を使用する場合**
   
   `main.cpp`を`main.cpp.bak`にリネームし、
   `main_simple.cpp`を`main.cpp`にリネームしてください。

2. **ビルド＆アップロード**
   
   ```bash
   pio run -t upload
   ```

3. **シリアルモニター**
   
   ```bash
   pio device monitor
   ```

### 出力例

```
========================================
  ESP32-C6 + SHT40 Environment Monitor
========================================

Sensor Serial: 0x12345678
Sensor initialized successfully!

#0001 [00:00:02] Temp: 24.52 °C [COMFORTABLE] | Hum: 48.32 % [COMFORTABLE] | [COMFORTABLE]
#0002 [00:00:04] Temp: 24.55 °C [COMFORTABLE] | Hum: 48.28 % [COMFORTABLE] | [COMFORTABLE]
```

## 設定変更

`include/config.h`で以下の設定を変更できます：

- **I2Cピン**: `I2C_SDA_PIN`, `I2C_SCL_PIN`
- **測定間隔**: `MEASUREMENT_INTERVAL_MS`
- **快適度閾値**: `TEMP_COMFORTABLE_*`, `HUMIDITY_COMFORTABLE_*`
- **出力形式**: `OUTPUT_JSON`を有効化でJSON出力

## ヒーター機能について

SHT40にはセンサー乾燥用の内蔵ヒーターがあります。

- 結露時のセンサー乾燥に有効
- 高湿度環境での測定精度向上
- 連続使用は避ける（センサー寿命に影響）

`main_heater.cpp`でヒーター機能のデモを確認できます。

## トラブルシューティング

### センサーが検出されない

1. 配線を確認（特にSDA/SCLの接続）
2. 電源電圧を確認（3.3V）
3. I2Cアドレス(0x44)が正しいか確認
4. プルアップ抵抗の有無を確認

### 測定値が不安定

1. デカップリングコンデンサ（100nF）を追加
2. センサーを熱源から離す
3. 急激な温度変化を避ける

## ライセンス

MIT License

## 参考リンク

- [Sensirion SHT40 Datasheet](https://sensirion.com/products/catalog/SHT40)
- [ESP32-C6 Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/)
- [PlatformIO Documentation](https://docs.platformio.org/)
