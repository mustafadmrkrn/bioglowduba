# NETA Duba (ESP32)

## Kurulum
1. `duba/secrets.example.h` dosyasını `duba/secrets.h` olarak kopyala, Wi-Fi bilgilerini yaz. (`secrets.h` git'e girmez.)
2. `duba/duba.ino` dosyasını Arduino IDE ile aç, kart: ESP32 Dev Module. **ESP32 core sürümü 2.0.17 olmalı** (Boards Manager > esp32 > 2.0.17); RadioHead 3.x ile derlenmiyor.
3. Kütüphaneler: Adafruit BMP085 Library, Adafruit MPU6050, Adafruit Unified Sensor, DHT sensor library, OneWire, DallasTemperature, TinyGPSPlus, RadioHead.

## Uyarılar
- AJ-SR04M ECHO ve bulanıklık sensörü 5V verebilir: ESP32'ye girmeden gerilim bölücü kullan.
- RF paketi: `N,sıcaklık,dalga,açı,gpsGeçerli,enlem,boylam`. Alıcı kodu buna göre güncellenmeli.

`docs/index.html`: arayüzün simülasyon verili demosu.
