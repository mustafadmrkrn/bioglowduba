# NETA Duba (ESP32)

## Kurulum
1. `duba/secrets.example.h` dosyasını `duba/secrets.h` olarak kopyala, Wi-Fi bilgilerini yaz. (`secrets.h` git'e girmez.)
2. `duba/duba.ino` dosyasını Arduino IDE ile aç, kart: ESP32 Dev Module. **ESP32 core sürümü 2.0.17 olmalı** (Boards Manager > esp32 > 2.0.17).
3. Kütüphaneler: Adafruit BMP085 Library, Adafruit MPU6050, Adafruit Unified Sensor, DHT sensor library, OneWire, DallasTemperature, TinyGPSPlus.

## Uyarılar
- AJ-SR04M ECHO ve bulanıklık sensörü 5V verebilir: ESP32'ye girmeden gerilim bölücü kullan.

`docs/index.html`: Firebase'den canlı veri okuyan web paneli (GitHub Pages).

## Geçmiş ölçümler
Cihaz her dakika `/duba/olcumler/<epoch>` yoluna kayıt yazar. `docs/gecmis.html` son 6 saat, 24 saat veya 7 günü grafikler ve CSV olarak indirir.
