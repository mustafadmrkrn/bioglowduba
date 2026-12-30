#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_BMP085.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <math.h>
#include "DHT.h"
#include "time.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <TinyGPSPlus.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

// --- WI-FI ---
#include "secrets.h"
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;

// --- NTP (Türkiye GMT+3) ---
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 3 * 3600;
const int   daylightOffset_sec = 0;

WiFiServer server(80);
bool sunucuBasladi = false;
unsigned long sonWifiDeneme = 0;

// --- Sensörler ---
#define DHTPIN 4
#define DHTTYPE DHT21
DHT dht(DHTPIN, DHTTYPE);

#define BUZZER_PIN 5
float isiEsikDegeri = 30.0;
const float ISI_HISTEREZIS = 1.0;
bool isiAlarm = false;

// BMP180
Adafruit_BMP085 bmp;
bool bmpBagli = false;

// GY-271 Pusula (kütüphanesiz)
int pusulaAdresi = 0;
int pusulaAci = -1;

// MPU6050 (ayrı hat: 32, 33)
#define MPU_SDA_PIN 32
#define MPU_SCL_PIN 33
Adafruit_MPU6050 mpu;
bool mpuBagli = false;

// Bulanıklık
#define TURBIDITY_PIN 35
const float TURB_BULANIK_V = 0.5;   
const float TURB_BERRAK_V  = 3.0;   
#define TB_BURST  64
#define TB_GECMIS 15
int tbGecmis[TB_GECMIS];
int tbIdx = 0, tbSayi = 0;

// Ultrasonik (AJ-SR04M)
#define TRIG_PIN 26
#define ECHO_PIN 27          
float mesafe = NAN;
float mesafeDalga = 0;
float mMin = 1e9, mMax = -1e9, mToplam = 0;
int mSayi = 0;
int usHata = 0;
unsigned long sonUs = 0;
unsigned long sonUltra = 0, sonUltraP = 0;

// DS18B20 (su sıcaklığı)
#define ONEWIRE_PIN 25       
OneWire oneWire(ONEWIRE_PIN);
DallasTemperature suSensor(&oneWire);
float suSicaklik = NAN;
bool dsBagli = false;
int dsDurum = 2;             
int dsHata = 0;

// GPS
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);
double dubaLat = 36.5400;    
double dubaLon = 32.0000;
int uyduSayisi = 0;
bool gpsKonumGecerli = false;
bool gpsVeriVar = false;

// Önbellek
float nem = NAN, sicaklik = NAN, basinc = NAN, voltaj = 0;
volatile float dalga = 0;
int ham = 0;
float turbYuzde = 0;
unsigned long sonOkuma = 0, sonPusula = 0;
float ivmeMin = 1e9, ivmeMax = -1e9;

// ================== PUSULA (GY-271) — KALİBRASYONLU OKUMA ==================
Preferences prefs;
const float MANYETIK_SAPMA = 5.5;   // Alanya yaklaşık, doğu (+)
int pusulaHata = 0;   
int xMin = 32767, xMax = -32768, yMin = 32767, yMax = -32768;
bool kalDegisti = false;
unsigned long sonKalKayit = 0, sonPusulaYaz = 0;
int kalMinAralik = 800;       
float fx = 0, fy = 0;
bool fIlk = true;

void kalYukle() {
  prefs.begin("pusula", false);
  xMin = prefs.getInt("xmin", 32767);  xMax = prefs.getInt("xmax", -32768);
  yMin = prefs.getInt("ymin", 32767);  yMax = prefs.getInt("ymax", -32768);
  prefs.end();
}

void kalKaydet() {
  prefs.begin("pusula", false);
  prefs.putInt("xmin", xMin);  prefs.putInt("xmax", xMax);
  prefs.putInt("ymin", yMin);  prefs.putInt("ymax", yMax);
  prefs.end();
}

void kalSifirla() {
  xMin = 32767; xMax = -32768; yMin = 32767; yMax = -32768;
  kalKaydet();
  fIlk = true;
  pusulaAci = -1;
  Serial.println("[Pusula] Kalibrasyon sifirlandi. Sensoru yatay tutup yavasca 360 derece cevir (~30 sn).");
}

void pusulaBaslat() {
  Wire.beginTransmission(0x0D);
  if (Wire.endTransmission() == 0) {                 
    pusulaAdresi = 0x0D;
    Wire.beginTransmission(0x0D); Wire.write(0x0B); Wire.write(0x01); Wire.endTransmission();  
    Wire.beginTransmission(0x0D); Wire.write(0x09); Wire.write(0x1D); Wire.endTransmission();  
    kalMinAralik = 800;
  } else {
    Wire.beginTransmission(0x1E);
    if (Wire.endTransmission() == 0) {               
      pusulaAdresi = 0x1E;
      Wire.beginTransmission(0x1E); Wire.write(0x02); Wire.write(0x00); Wire.endTransmission(); 
      kalMinAralik = 250;
    }
  }
  if (pusulaAdresi != 0) {
    kalYukle();
  }
}

bool pusulaHam(int &x, int &y) {
  uint8_t b[6];
  if (pusulaAdresi == 0x0D) {
    Wire.beginTransmission(0x0D); Wire.write(0x00);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(0x0D, 6) != 6) return false;
    for (int i = 0; i < 6; i++) b[i] = Wire.read();
    x = (int16_t)(b[0] | (b[1] << 8));               
    y = (int16_t)(b[2] | (b[3] << 8));               
    return true;
  }
  if (pusulaAdresi == 0x1E) {
    Wire.beginTransmission(0x1E); Wire.write(0x03);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(0x1E, 6) != 6) return false;
    for (int i = 0; i < 6; i++) b[i] = Wire.read();
    x = (int16_t)((b[0] << 8) | b[1]);               
    y = (int16_t)((b[4] << 8) | b[5]);               
    return true;
  }
  return false;
}

void pusulaOku() {
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == 'c' || ch == 'C') kalSifirla();
  }
  int x, y;
  if (!pusulaHam(x, y)) {
    if (pusulaHata < 5 && ++pusulaHata >= 5) { pusulaAci = -1; fIlk = true; }
    return;
  }
  pusulaHata = 0;
  if (x == 0 && y == 0) return;
  
  if (x < xMin) { xMin = x; kalDegisti = true; }
  if (x > xMax) { xMax = x; kalDegisti = true; }
  if (y < yMin) { yMin = y; kalDegisti = true; }
  if (y > yMax) { yMax = y; kalDegisti = true; }
  if (kalDegisti && millis() - sonKalKayit > 5000) {   
    kalKaydet();
    kalDegisti = false;
    sonKalKayit = millis();
  }

  int rx = xMax - xMin, ry = yMax - yMin;
  bool kalibre = (rx >= kalMinAralik && ry >= kalMinAralik);

  float cx = x, cy = y;
  if (kalibre) {
    float ox = (xMax + xMin) / 2.0, oy = (yMax + yMin) / 2.0;   
    float ort = (rx + ry) / 4.0;                                
    cx = (x - ox) * ort / (rx / 2.0);                           
    cy = (y - oy) * ort / (ry / 2.0);
  }

  if (fIlk) { fx = cx; fy = cy; fIlk = false; }
  else      { fx += 0.3 * (cx - fx); fy += 0.3 * (cy - fy); }

  float aci = atan2(fy, fx) * 180.0 / PI + MANYETIK_SAPMA;
  while (aci < 0) aci += 360;
  while (aci >= 360) aci -= 360;
  pusulaAci = (int)aci;
}

// ================== WEB ARAYÜZÜ (HTML KISMI AYNI) ==================
const char PAGE[] = R"rawliteral(
<!DOCTYPE html><html lang="tr"><head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>NETA Otonom Duba</title>
<style>
:root{
  --bg:#060b16; --panel:#0e1626; --panel2:#121c30; --line:#1e2b45;
  --text:#e8eefc; --mute:#7f8fb0; --acc:#38bdf8; --ok:#34d399; --warn:#fbbf24; --bad:#f87171;
  --mono:ui-monospace,"SF Mono","Cascadia Mono",Consolas,monospace;
  --sans:-apple-system,"Segoe UI",Roboto,Inter,Helvetica,Arial,sans-serif;
}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font-family:var(--sans);
  background-image:radial-gradient(1000px 500px at 50% -10%,#10284a 0%,transparent 70%);min-height:100vh}
.wrap{max-width:1080px;margin:0 auto;padding:18px}
.top{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;margin-bottom:16px}
.brand{display:flex;align-items:center;gap:12px}
.logo{width:38px;height:38px;border-radius:10px;background:linear-gradient(135deg,#0ea5e9,#2563eb);display:grid;place-items:center;font-weight:800}
.brand h1{font-size:17px;margin:0;letter-spacing:.14em}
.brand p{margin:2px 0 0;font-size:11px;color:var(--mute);letter-spacing:.12em}
.pills{display:flex;gap:8px;flex-wrap:wrap}
.pill{display:flex;align-items:center;gap:7px;font-size:12px;padding:6px 11px;border-radius:999px;background:var(--panel);border:1px solid var(--line);color:var(--mute)}
.dot{width:8px;height:8px;border-radius:50%;background:var(--mute)}
.dot.ok{background:var(--ok);box-shadow:0 0 8px var(--ok)} .dot.bad{background:var(--bad);box-shadow:0 0 8px var(--bad)}
.banner{display:none;margin-bottom:14px;padding:12px 16px;border-radius:12px;background:rgba(248,113,113,.12);border:1px solid rgba(248,113,113,.5);color:#fecaca;font-weight:600;font-size:14px}
.hero{display:grid;grid-template-columns:1.2fr 1fr;gap:14px;margin-bottom:14px}
.card{background:linear-gradient(180deg,var(--panel2),var(--panel));border:1px solid var(--line);border-radius:16px;padding:18px;position:relative;overflow:hidden}
.lbl{font-size:11px;letter-spacing:.14em;text-transform:uppercase;color:var(--mute);font-weight:600}
.clock{font-family:var(--mono);font-size:clamp(36px,7vw,55px);font-weight:700;letter-spacing:.02em;margin:6px 0 2px;font-variant-numeric:tabular-nums;white-space:nowrap}
.date{color:var(--mute);font-size:14px}
.sync{margin-top:10px;font-size:11px;color:var(--mute)}
.sea{display:flex;flex-direction:column;justify-content:space-between}
.state{font-size:22px;font-weight:700;margin-top:6px}
.wavebox{height:70px;margin:8px -18px -18px;position:relative;overflow:hidden}
.wavebox svg{position:absolute;left:0;bottom:0;width:200%;height:100%;animation:drift var(--spd,6s) linear infinite}
.wavebox svg.b{opacity:.5;animation-duration:calc(var(--spd,6s)*1.6);animation-direction:reverse}
@keyframes drift{to{transform:translateX(-50%)}}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:14px}
.val{font-size:34px;font-weight:700;margin:8px 0 2px;font-variant-numeric:tabular-nums}
.val small{font-size:15px;color:var(--acc);font-weight:500;margin-left:4px}
.sub{font-size:12px;color:var(--mute)}
.spark{width:100%;height:38px;margin-top:10px;display:block}
.bar{height:8px;border-radius:99px;background:#0a1220;border:1px solid var(--line);margin-top:12px;overflow:hidden}
.bar i{display:block;height:100%;width:0;border-radius:99px;background:linear-gradient(90deg,var(--acc),var(--ok));transition:width .6s}
#compDir{font-size:clamp(18px,2.8vh,26px)}
.dial{position:absolute;right:10px;top:10px;width:46px;height:46px}
#compNeedle{transform-origin:50px 50px;transition:transform .5s cubic-bezier(.4,0,.2,1)}
.sky{margin-bottom:14px}
.scene{position:relative;background:#0e1626;margin-top:10px;border-radius:14px;overflow:hidden;aspect-ratio:12/5;max-height:340px;border:1px solid var(--line)}
.scene svg{width:100%;height:100%;display:block;--cloud:#fff;--wave:rgba(255,255,255,.16);--wave2:rgba(255,255,255,.10)}
.cu{fill:var(--cloud)}
.cl{animation:cdrift linear infinite}
@keyframes cdrift{from{transform:translateX(-300px)}to{transform:translateX(900px)}}
.rays{animation:spin 50s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
.swv{animation:swv 14s linear infinite}
.swv.r{animation-duration:22s;animation-direction:reverse}
@keyframes swv{to{transform:translateX(-600px)}}
.tw{animation:tw 3s ease-in-out infinite}
@keyframes tw{0%,100%{opacity:1}50%{opacity:.25}}
.skyinfo{position:absolute;left:8px;right:8px;bottom:8px;display:flex;flex-wrap:wrap;gap:6px}
.skyinfo div{background:rgba(6,11,22,.62);backdrop-filter:blur(6px);border:1px solid rgba(255,255,255,.1);border-radius:8px;padding:5px 9px}
.skyinfo span{display:block;font-size:8.5px;letter-spacing:.1em;text-transform:uppercase;color:#a9b6d3;margin-bottom:1px}
.skyinfo b{font-size:12px;font-variant-numeric:tabular-nums}
.mapc{margin-bottom:14px;display:flex;flex-direction:column}
.mapbox{position:relative;height:300px;margin-top:10px;border-radius:14px;overflow:hidden;border:1px solid var(--line);background:#0a1220}
#map{position:absolute;inset:0}
.mapoff{position:absolute;inset:0;z-index:5;display:none;flex-direction:column;align-items:center;justify-content:center;gap:10px;text-align:center;padding:20px;color:var(--mute);font-size:12px;background-color:#0a1220;background-image:linear-gradient(rgba(255,255,255,.04) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.04) 1px,transparent 1px);background-size:32px 32px}
.mapoff b{color:var(--text);font-size:14px;font-variant-numeric:tabular-nums}
.mapmsg{display:none;position:absolute;top:8px;left:50%;transform:translateX(-50%);z-index:900;background:rgba(127,29,29,.88);color:#fecaca;border-radius:8px;padding:5px 10px;font-size:11px}
.coord{position:absolute;left:8px;bottom:8px;z-index:800;display:flex;gap:10px;align-items:center;background:rgba(6,11,22,.74);backdrop-filter:blur(6px);border:1px solid rgba(255,255,255,.12);border-radius:8px;padding:6px 10px;font-size:11px}
.coord b{font-family:var(--mono);font-size:11.5px;font-weight:600}
.coord a{color:var(--acc);text-decoration:none;font-weight:600}
.buoy{position:relative;width:34px;height:34px}
.buoy i{position:absolute;left:11px;top:11px;width:12px;height:12px;border-radius:50%;background:#f97316;border:2px solid #fff;box-shadow:0 0 10px rgba(249,115,22,.9)}
.buoy b{position:absolute;inset:0;border-radius:50%;border:2px solid #f97316;animation:pulse 2s ease-out infinite}
@keyframes pulse{0%{transform:scale(.3);opacity:.9}100%{transform:scale(1.25);opacity:0}}
.leaflet-container{background:#0a1220;font-family:var(--sans)}
.leaflet-control-layers,.leaflet-bar a{background:#0e1626!important;color:#e8eefc!important;border-color:#1e2b45!important}
@media(max-width:760px){.hero{grid-template-columns:1fr}}
@media (min-width:900px) and (min-height:560px){
  html,body{height:100%;overflow:hidden}
  body{min-height:0}
  .wrap{max-width:none;height:100dvh;display:flex;flex-direction:column;padding:10px 16px}
  .top{margin-bottom:10px}
  .banner{margin-bottom:8px;padding:8px 14px}
  .main{display:grid;grid-template-columns:minmax(250px,.62fr) 1fr 1.2fr;gap:12px;flex:1;min-height:0}
  .hero{display:grid;grid-template-columns:1fr;grid-template-rows:1fr 1fr;gap:12px;margin:0;min-height:0}
  .clock{font-size:clamp(28px,min(6.5vh,3.6vw),55px)}
  .card{padding:14px}
  .state{font-size:20px}
  .wavebox{margin:6px -14px -14px;height:60px}
  .sky{margin:0;display:flex;flex-direction:column}
  .scene{flex:1;min-height:0;aspect-ratio:auto;max-height:none;margin-top:8px}
  .mapc{margin:0}
  .mapbox{flex:1;height:auto;min-height:0}
  .grid{grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px;margin-top:12px}
  .grid .card{padding:12px 14px}
  .val{font-size:clamp(18px,min(3.2vh,1.8vw),30px);margin:4px 0 0}
  .spark{height:28px;margin-top:6px}
  .bar{margin-top:8px}
}
</style></head><body><div class="wrap">

<div class="top">
  <div class="brand"><div class="logo">N</div><div><h1>NETA DUBA</h1><p>OTONOM DENİZ ÜSTÜ GÖZLEM İSTASYONU</p></div></div>
  <div class="pills">
    <div class="pill"><span class="dot" id="dLink"></span><span id="tLink">Bağlanıyor</span></div>
    <div class="pill">Wi-Fi <b id="rssi" style="color:var(--text)">--</b> dBm</div>
    <div class="pill">GPS <b id="gpsStat" style="color:var(--text)">--</b></div>
    <div class="pill">Çalışma <b id="up" style="color:var(--text)">--</b></div>
  </div>
</div>

<div class="banner" id="alarm">🚨 SICAKLIK UYARISI: eşik değeri aşıldı</div>

<div class="main">
<div class="hero">
  <div class="card">
    <div class="lbl">Yerel Saat · Türkiye (GMT+3)</div>
    <div class="clock" id="clk">--:--:--</div>
    <div class="date" id="dt">--</div>
    <div class="sync" id="sync">Saat bekleniyor…</div>
  </div>
  <div class="card sea" id="seaCard">
    <div>
      <div class="lbl">Deniz Durumu</div>
      <div class="state" id="wState">--</div>
      <div class="val"><span id="wVal">--</span><small>titreşim indeksi</small></div>
    </div>
    <div class="wavebox">
      <svg class="b" viewBox="0 0 400 70" preserveAspectRatio="none"><path id="w2" fill="#38bdf8" d=""/></svg>
      <svg viewBox="0 0 400 70" preserveAspectRatio="none"><path id="w1" fill="#0ea5e9" d=""/></svg>
    </div>
  </div>
</div>

<div class="card sky" id="sky">
  <div class="lbl">Güneş &amp; Ay · Gökyüzü</div>
  <div class="scene"><svg id="skySvg" viewBox="0 0 600 240" preserveAspectRatio="xMidYMid meet">
    <defs>
      <linearGradient id="skyG" gradientUnits="userSpaceOnUse" x1="0" y1="0" x2="0" y2="180"><stop id="sg0" offset="0" stop-color="#1a66b0"/><stop id="sg1" offset="1" stop-color="#8fd0f5"/></linearGradient>
      <linearGradient id="seaG" gradientUnits="userSpaceOnUse" x1="0" y1="180" x2="0" y2="240"><stop id="se0" offset="0" stop-color="#2b8fd0"/><stop id="se1" offset="1" stop-color="#0b3a63"/></linearGradient>
      <radialGradient id="sunGl"><stop offset="0" stop-color="#fff2b0" stop-opacity=".95"/><stop offset=".35" stop-color="#ffc94a" stop-opacity=".45"/><stop offset="1" stop-color="#ff9a3c" stop-opacity="0"/></radialGradient>
      <radialGradient id="moonGl"><stop offset="0" stop-color="#cfe3ff" stop-opacity=".55"/><stop offset="1" stop-color="#93c5fd" stop-opacity="0"/></radialGradient>
      <g id="cld"><ellipse cx="0" cy="0" rx="46" ry="13"/><circle cx="-18" cy="-9" r="15"/><circle cx="6" cy="-16" r="20"/><circle cx="30" cy="-6" r="13"/></g>
    </defs>
    <rect x="-1200" y="-800" width="3000" height="980" fill="url(#skyG)"/>
    <g id="stars"></g>
    <path d="M50 180 A250 130 0 0 1 550 180" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width="1.2" stroke-dasharray="3 5"/>
    <g id="sunG" style="display:none"><circle r="62" fill="url(#sunGl)"/><g class="rays" id="rays" stroke="#ffd23f" stroke-width="3" stroke-linecap="round"></g><circle id="sunCore" r="17" fill="#ffd23f"/></g>
    <g id="moonG" style="display:none"><circle r="48" fill="url(#moonGl)"/><g id="moonBody"></g></g>
    <g class="cl" id="cl0" style="animation-duration:75s;animation-delay:-30s"><use href="#cld" class="cu" transform="translate(0,60) scale(1.1)"/></g>
    <g class="cl" id="cl1" style="animation-duration:100s;animation-delay:-70s"><use href="#cld" class="cu" transform="translate(0,105) scale(.8)"/></g>
    <g class="cl" id="cl2" style="animation-duration:125s;animation-delay:-10s"><use href="#cld" class="cu" transform="translate(0,38) scale(.95)"/></g>
    <rect x="-1200" y="180" width="3000" height="700" fill="url(#seaG)"/>
    <g id="refl"></g>
    <g class="swv"><path id="wv" style="fill:var(--wave)"/></g>
    <g class="swv r"><path id="wv2" style="fill:var(--wave2)"/></g>
    <text id="tSr" x="50" y="201" text-anchor="middle" fill="#fff" fill-opacity=".85" font-size="12" font-weight="600">Doğuş --</text>
    <text id="tSs" x="550" y="201" text-anchor="middle" fill="#fff" fill-opacity=".85" font-size="12" font-weight="600">Batış --</text>
  </svg>
  <div class="skyinfo">
    <div><span>Durum</span><b id="skyState">--</b></div>
    <div><span>Sonraki olay</span><b id="remain">--</b></div>
  </div></div>
</div>

<div class="card mapc" id="mapCard">
  <div class="lbl">Konum · Canlı GPS Haritası</div>
  <div class="mapbox">
    <div id="map"></div>
    <div class="mapoff" id="mapFb"><div class="buoy"><i></i><b></b></div><b id="fbCoord">--</b><span>Harita için internet bağlantısı gerekir</span></div>
    <div class="mapmsg" id="mapMsg">Harita karoları yüklenemedi (internet?)</div>
    <div class="coord"><b id="coordTxt">--</b><a id="gmap" target="_blank" rel="noopener">Haritada aç ↗</a></div>
  </div>
</div>
</div>

<div class="grid">
  <!-- PUSULA -->
  <div class="card"><div class="lbl">Duba Yönü</div>
    <svg class="dial" viewBox="0 0 100 100">
      <circle cx="50" cy="50" r="46" fill="none" stroke="#33466b" stroke-width="3"/>
      <text x="50" y="19" text-anchor="middle" font-size="15" fill="#f87171" font-weight="700">K</text>
      <g id="compNeedle"><polygon points="50,24 57,50 43,50" fill="#f87171"/><polygon points="50,76 57,50 43,50" fill="#7f8fb0"/></g>
    </svg>
    <div class="val"><span id="compDir">--</span></div>
    <div class="sub">Açı: <b id="compDeg" style="color:var(--text)">--</b>°</div>
  </div>

  <!-- HAVA SICAKLIĞI -->
  <div class="card"><div class="lbl">Hava Sıcaklığı</div>
    <div class="val"><span id="t">--</span><small>°C</small></div>
    <div class="sub">Alarm eşiği: <span id="esik">--</span> °C</div>
    <svg class="spark" id="sT" viewBox="0 0 100 30" preserveAspectRatio="none"></svg></div>

  <!-- BAĞIL NEM -->
  <div class="card"><div class="lbl">Bağıl Nem</div>
    <div class="val"><span id="h">--</span><small>%</small></div>
    <div class="bar"><i id="hBar"></i></div>
    <svg class="spark" id="sH" viewBox="0 0 100 30" preserveAspectRatio="none"></svg></div>

  <!-- HAVA BASINCI -->
  <div class="card"><div class="lbl">Hava Basıncı</div>
    <div class="val"><span id="p">--</span><small>hPa</small></div>
    <div class="sub" id="pTrend">BMP180</div>
    <svg class="spark" id="sP" viewBox="0 0 100 30" preserveAspectRatio="none"></svg></div>

  <!-- SU BERRAKLIĞI -->
  <div class="card"><div class="lbl">Su Berraklığı</div>
    <div class="val"><span id="tb">--</span><small>%</small></div>
    <div class="sub" id="tbTxt">--</div>
    <div class="bar"><i id="tbBar"></i></div></div>

  <!-- SU SEVİYESİ (ultrasonik) -->
  <div class="card"><div class="lbl">Su Seviyesi</div>
    <div class="val"><span id="dist">--</span><small>cm</small></div>
    <div class="sub">Dalga yüksekliği: <b id="dw" style="color:var(--text)">--</b> cm</div>
    <svg class="spark" id="sD" viewBox="0 0 100 30" preserveAspectRatio="none"></svg></div>

  <!-- SU SICAKLIĞI (DS18B20) -->
  <div class="card"><div class="lbl">Su Sıcaklığı</div>
    <div class="val"><span id="sw">--</span><small>°C</small></div>
    <div class="sub" id="swSub">--</div>
    <svg class="spark" id="sW" viewBox="0 0 100 30" preserveAspectRatio="none"></svg></div>
</div>

</div>

<script>
const $=id=>document.getElementById(id);
const N=60, H={t:[],h:[],p:[],d:[],sw:[]};
let offset=0, synced=false, fail=0, TZ=10800, LAT=36.54, LON=32.0, lastSky=0, HUM=null, WAVE=0, skyOk=false, lastB=-1, GPSOK=false;

const hm=x=>{x=((x%1440)+1440)%1440;return pad(Math.floor(x/60))+":"+pad(Math.floor(x%60));};

function sunTimes(y,m,dd){
  const N=(Date.UTC(y,m,dd)-Date.UTC(y,0,0))/864e5, g=2*Math.PI/365*(N-1);
  const eqt=229.18*(0.000075+0.001868*Math.cos(g)-0.032077*Math.sin(g)-0.014615*Math.cos(2*g)-0.040849*Math.sin(2*g));
  const dec=0.006918-0.399912*Math.cos(g)+0.070257*Math.sin(g)-0.006758*Math.cos(2*g)+0.000907*Math.sin(2*g)-0.002697*Math.cos(3*g)+0.00148*Math.sin(3*g);
  const la=LAT*Math.PI/180;
  let c=Math.cos(90.833*Math.PI/180)/(Math.cos(la)*Math.cos(dec))-Math.tan(la)*Math.tan(dec);
  c=Math.max(-1,Math.min(1,c));
  const ha=Math.acos(c)*180/Math.PI;
  return [720-4*(LON+ha)-eqt+TZ/60, 720-4*(LON-ha)-eqt+TZ/60];
}
function moonInfo(utcMs){
  const jd=utcMs/864e5+2440587.5;
  const p=(((jd-2451550.26)/29.530588853)%1+1)%1;
  return {p:p,k:(1-Math.cos(2*Math.PI*p))/2};
}
function moonSvg(p,r){
  const c=Math.cos(2*Math.PI*p), rx=(r*Math.abs(c)).toFixed(2), wax=p<0.5;
  const outer=wax?1:0, term=wax?(c>0?0:1):(c>0?1:0);
  let s='<circle r="'+r+'" fill="#1b2740" stroke="#4a6396" stroke-width=".8"/>';
  if(p>0.01&&p<0.99)s+='<path d="M0 '+(-r)+' A'+r+' '+r+' 0 0 '+outer+' 0 '+r+' A'+rx+' '+r+' 0 0 '+term+' 0 '+(-r)+'Z" fill="#f1f5ff"/>';
  return s;
}

const PAL={day:["#1a66b0","#8fd0f5","#2b8fd0","#0b3a63","#ffffff"],
           twi:["#3a2b73","#f59e6b","#c2643f","#1a2547","#ffc9a8"],
           night:["#040816","#0f1d3f","#0b1a35","#050a18","#41527a"]};
const h2r=h=>[1,3,5].map(i=>parseInt(h.substr(i,2),16));
const mixc=(a,b,w)=>{const x=h2r(a),y=h2r(b);return "rgb("+x.map((v,i)=>Math.round(v+(y[i]-v)*w)).join(",")+")";};
const cl01=v=>Math.max(0,Math.min(1,v));
function seaPath(y,a,ph){let d="M-1200 800 L-1200 "+y;for(let x=-1200;x<=1800;x+=10)d+=" L"+x+" "+(y+a*Math.sin(x/100*2*Math.PI+ph)).toFixed(1);return d+" L1800 800 Z";}

function skyInit(){
  let s="";
  for(let i=0;i<44;i++){s+='<circle class="tw" cx="'+((i*97)%1000-200)+'" cy="'+((i*53)%260-90)+'" r="'+(i%3?0.9:1.5)+'" fill="#fff" style="animation-delay:-'+((i%7)*0.4)+'s"/>';}
  $("stars").innerHTML=s; s="";
  for(let i=0;i<12;i++){const a=i*Math.PI/6,r1=25,r2=(i%2?34:42);s+='<line x1="'+(r1*Math.cos(a)).toFixed(1)+'" y1="'+(r1*Math.sin(a)).toFixed(1)+'" x2="'+(r2*Math.cos(a)).toFixed(1)+'" y2="'+(r2*Math.sin(a)).toFixed(1)+'"/>';}
  $("rays").innerHTML=s; s="";
  [26,22,18,14,10,7,5].forEach((w,i)=>{s+='<rect class="tw" x="'+(-w)+'" y="'+(185+i*8)+'" width="'+(2*w)+'" height="1.8" rx=".9" style="animation-delay:-'+(i*0.35)+'s"/>';});
  $("refl").innerHTML=s;
}

function sky(d){
  const k=Math.floor(Date.now()/3000); if(k===lastSky)return; lastSky=k;
  if(!skyOk){skyInit();skyOk=true;}
  const now=d.getUTCHours()*60+d.getUTCMinutes()+d.getUTCSeconds()/60;
  const [rise,set]=sunTimes(d.getUTCFullYear(),d.getUTCMonth(),d.getUTCDate());
  const day=now>=rise&&now<=set, mo=moonInfo(d.getTime()-TZ*1000);
  let f,a,rem;
  if(day){f=(now-rise)/(set-rise);a=Math.min(now-rise,set-now);rem=set-now;}
  else{const dn=now>=set?now-set:now+1440-set, du=now<rise?rise-now:rise+1440-now; f=dn/(dn+du); a=-Math.min(dn,du); rem=du;}
  const c=i=>a>=60?PAL.day[i]:a>=0?mixc(PAL.twi[i],PAL.day[i],a/60):a>-60?mixc(PAL.twi[i],PAL.night[i],-a/60):PAL.night[i];
  $("sg0").setAttribute("stop-color",c(0)); $("sg1").setAttribute("stop-color",c(1));
  $("se0").setAttribute("stop-color",c(2)); $("se1").setAttribute("stop-color",c(3));
  const sv=$("skySvg");
  sv.style.setProperty("--cloud",c(4));
  sv.style.setProperty("--wave",a>0?"rgba(255,255,255,.16)":"rgba(147,197,253,.12)");
  sv.style.setProperty("--wave2",a>0?"rgba(255,255,255,.10)":"rgba(147,197,253,.08)");
  $("stars").style.opacity=cl01(-a/60);
  const alt=Math.sin(Math.PI*f), x=(300-250*Math.cos(Math.PI*f)).toFixed(1), y=(180-130*alt).toFixed(1);
  let rc;
  if(day){
    const sc=(1+(1-alt)*0.35).toFixed(2); rc=mixc("#ff5a2a","#ffd23f",cl01(alt*2.5));
    $("sunG").style.display=""; $("moonG").style.display="none";
    $("sunG").setAttribute("transform","translate("+x+","+y+") scale("+sc+")");
    $("sunCore").setAttribute("fill",rc); $("rays").setAttribute("stroke",rc);
  }else{
    rc="#dbeafe"; $("sunG").style.display="none"; $("moonG").style.display="";
    $("moonG").setAttribute("transform","translate("+x+","+y+")");
    $("moonBody").innerHTML=moonSvg(mo.p,16);
  }
  $("refl").setAttribute("fill",rc); $("refl").setAttribute("transform","translate("+x+",0)");
  $("refl").style.opacity=day?0.85:(0.25+0.5*mo.k);
  const bk=WAVE>=20?2:WAVE>0?1:0;
  if(bk!==lastB){lastB=bk;
    const am=[2,6,10][bk], sp=[14,8,4][bk];
    $("wv").setAttribute("d",seaPath(184,am,0)); $("wv2").setAttribute("d",seaPath(190,am*1.2,2));
    document.querySelectorAll(".swv").forEach((e,i)=>{e.style.animationDuration=(i?sp*1.6:sp)+"s";});
  }
  $("skyState").textContent=day?"☀️ Gündüz":"🌙 Gece";
  $("skyState").style.color=day?"#fbbf24":"#93c5fd";
  $("remain").textContent=(day?"Batışa ":"Doğuşa ")+Math.floor(rem/60)+" sa "+Math.floor(rem%60)+" dk";
  $("tSr").textContent="Doğuş "+hm(rise); $("tSs").textContent="Batış "+hm(set);
}

// ---------- HARİTA (Leaflet, internet gerekir) ----------
let mapObj=null, mapMk=null, mapReq=false, mapLat=null, mapLon=null;
const coordText=()=>LAT.toFixed(5)+"° K · "+LON.toFixed(5)+"° D"+(GPSOK?"":" (varsayılan)");
function mapFail(){ if(mapObj)return; $("mapFb").style.display="flex"; $("fbCoord").textContent=coordText(); }
function loadMap(){
  const l=document.createElement("link");l.rel="stylesheet";l.href="https://cdnjs.cloudflare.com/ajax/libs/leaflet/1.9.4/leaflet.min.css";document.head.appendChild(l);
  const sc=document.createElement("script");sc.src="https://cdnjs.cloudflare.com/ajax/libs/leaflet/1.9.4/leaflet.min.js";
  sc.onload=initMap; sc.onerror=mapFail; document.head.appendChild(sc);
  setTimeout(()=>{if(!mapObj)mapFail();},8000);
}
function initMap(){
  if(typeof L==="undefined"||mapObj)return;
  $("mapFb").style.display="none";
  mapObj=L.map("map").setView([LAT,LON],13);
  const t=L.tileLayer("https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/tile/{z}/{y}/{x}",{maxZoom:18,attribution:"Tiles © Esri"});
  let er=0, ok=false;
  t.on("tileload",()=>{ok=true;$("mapMsg").style.display="none";});
  t.on("tileerror",()=>{if(++er>4&&!ok)$("mapMsg").style.display="block";});
  t.addTo(mapObj);
  mapMk=L.marker([LAT,LON],{icon:L.divIcon({className:"",html:'<div class="buoy"><i></i><b></b></div>',iconSize:[34,34],iconAnchor:[17,17]})})
    .addTo(mapObj).bindTooltip("NETA Duba",{direction:"top",offset:[0,-14]});
  mapLat=LAT; mapLon=LON;
  setTimeout(()=>mapObj.invalidateSize(),300);
  window.addEventListener("resize",()=>mapObj.invalidateSize());
}
function mapSync(){
  $("coordTxt").textContent=coordText();
  $("gmap").href="https://www.google.com/maps?q="+LAT+","+LON;
  if(!mapReq){mapReq=true;loadMap();}
  if(mapObj&&(Math.abs(LAT-mapLat)>0.00001||Math.abs(LON-mapLon)>0.00001)){mapLat=LAT;mapLon=LON;mapMk.setLatLng([LAT,LON]);mapObj.setView([LAT,LON]);}
}

function wavePath(amp,phase){
  let d="M0 70 L0 "+(35), n=40;
  for(let i=0;i<=n;i++){const x=i*400/n;d+=" L"+x+" "+(35-amp*Math.sin(i/n*Math.PI*8+phase)).toFixed(1);}
  return d+" L400 70 Z";
}
function spark(id,a,col){
  const s=$(id); if(a.length<2){s.innerHTML="";return;}
  const mn=Math.min(...a),mx=Math.max(...a),r=(mx-mn)||1;
  const pts=a.map((v,i)=>(i*100/(N-1)).toFixed(1)+","+(28-(v-mn)/r*24).toFixed(1)).join(" ");
  const last=(a.length-1)*100/(N-1);
  s.innerHTML='<polygon points="0,30 '+pts+' '+last+',30" fill="'+col+'" opacity=".12"/><polyline points="'+pts+'" fill="none" stroke="'+col+'" stroke-width="1.5" vector-effect="non-scaling-stroke"/>';
}
function push(k,v){if(v==null)return;H[k].push(v);if(H[k].length>N)H[k].shift();}
const f=(v,d=1)=>v==null?"--":v.toFixed(d);
const pad=n=>String(n).padStart(2,"0");
const gun=["Pazar","Pazartesi","Salı","Çarşamba","Perşembe","Cuma","Cumartesi"];
const ay=["Ocak","Şubat","Mart","Nisan","Mayıs","Haziran","Temmuz","Ağustos","Eylül","Ekim","Kasım","Aralık"];

function getCompassDirection(deg){
  if(deg<0||isNaN(deg))return "Bağlı Değil";
  const val=Math.floor((deg/45)+0.5)%8;
  return ["Kuzey","Kuzeydoğu","Doğu","Güneydoğu","Güney","Güneybatı","Batı","Kuzeybatı"][val];
}
// İbreyi 359°→1° geçişinde ters yöne döndürmemek için açıyı biriktirir
let compAcc=0, compPrev=null;
function needle(deg){
  if(compPrev===null){compAcc=deg;}
  else{compAcc+=((deg-compPrev+540)%360)-180;}
  compPrev=deg;
  $("compNeedle").style.transform="rotate("+compAcc+"deg)";
}

function tick(){
  if(!synced)return;
  const d=new Date(Date.now()+offset);
  $("clk").textContent=pad(d.getUTCHours())+":"+pad(d.getUTCMinutes())+":"+pad(d.getUTCSeconds());
  $("dt").textContent=d.getUTCDate()+" "+ay[d.getUTCMonth()]+" "+d.getUTCFullYear()+", "+gun[d.getUTCDay()];
  sky(d);
}
setInterval(tick,250);

const DSM={1:"Hat LOW: 4.7k direnç yok ya da DATA, GND'ye kısa",2:"Cihaz bulunamadı: 3 kabloyu kontrol et",3:"Okuma hatası (CRC): kablo/gürültü",4:"Ölçüm başlatılıyor…"};

function render(d){
  if(d.epoch<100000) fetch("/api/settime?e="+Math.floor(Date.now()/1000)).catch(()=>{});
  if(d.epoch>100000){offset=(d.epoch+d.tz)*1000-Date.now();synced=true;$("sync").textContent="● Saat senkronize";$("sync").style.color="var(--ok)";}
  else{$("sync").textContent="⏳ Saat bekleniyor…";$("sync").style.color="var(--warn)";}

  TZ=d.tz; LAT=d.lat; LON=d.lon; HUM=d.h; WAVE=d.w||0; GPSOK=!!d.gps; mapSync();
  $("rssi").textContent=d.rssi;

  // GPS durumu
  if(d.gps){$("gpsStat").textContent=d.sat+" Uydu · Fix";$("gpsStat").style.color="var(--ok)";}
  else if(d.gpsd){$("gpsStat").textContent=(d.sat>0?d.sat+" Uydu · ":"")+"Aranıyor…";$("gpsStat").style.color="var(--warn)";}
  else{$("gpsStat").textContent="Bağlı değil";$("gpsStat").style.color="var(--bad)";}

  // Pusula
  if(d.comp>=0){
    $("compDeg").textContent=d.comp;
    $("compDir").textContent=getCompassDirection(d.comp);
    needle(d.comp);
  }else{
    $("compDir").textContent="Bağlı Değil"; $("compDeg").textContent="--";
  }

  const s=d.up,hh=Math.floor(s/3600),mm=Math.floor(s%3600/60);
  $("up").textContent=hh+"s "+mm+"dk";
  $("t").textContent=f(d.t); $("h").textContent=f(d.h); $("esik").textContent=f(d.esik,0);
  $("hBar").style.width=(d.h||0)+"%";
  $("p").textContent=d.p==null?"Bağlı değil":f(d.p);
  push("t",d.t);push("h",d.h);push("p",d.p);
  spark("sT",H.t,"#f87171");spark("sH",H.h,"#38bdf8");spark("sP",H.p,"#a78bfa");
  $("alarm").style.display=d.alarm?"block":"none";
  $("tb").textContent=f(d.tb,0); $("tbBar").style.width=d.tb+"%";
  $("tbTxt").textContent=d.tb>70?"Berrak":d.tb>35?"Orta bulanıklık":"Yüksek bulanıklık";

  // Su sıcaklığı (DS18B20)
  $("sw").textContent=d.sw==null?"Yok":f(d.sw);
  $("swSub").textContent=d.sw==null?(DSM[d.dsd]||"Sensör okunamıyor"):(d.t==null?"":"Havadan farkı: "+((d.t-d.sw)>=0?"+":"")+f(d.t-d.sw)+" °C");
  push("sw",d.sw); spark("sW",H.sw,"#22d3ee");

  // Su seviyesi (ultrasonik)
  $("dist").textContent=d.d==null?"Yok":f(d.d);
  $("dw").textContent=d.d==null?"--":f(d.dw);
  push("d",d.d); spark("sD",H.d,"#34d399");

  // Deniz durumu (MPU6050)
  if(d.w==null){$("wState").textContent="Sensör yok";$("wVal").textContent="--";return;}
  $("wVal").textContent=f(d.w);
  let st="Durgun / Sakin",c="#34d399",amp=2,spd=9;
  if(d.w>=20){st="Şiddetli / Fırtına";c="#f87171";amp=18;spd=2.2;}
  else if(d.w>0){st="Hafif Dalgalı";c="#fbbf24";amp=8;spd=4.5;}
  $("wState").textContent=st;$("wState").style.color=c;
  $("w1").setAttribute("d",wavePath(amp,0));$("w2").setAttribute("d",wavePath(amp*.8,2));
  $("seaCard").style.setProperty("--spd",spd+"s");
}

function link(ok){
  $("dLink").className="dot "+(ok?"ok":"bad");
  $("tLink").textContent=ok?"Canlı":"Bağlantı koptu";
}
async function poll(){
  try{
    const r=await fetch("/api/data",{cache:"no-store"});
    render(await r.json()); fail=0; link(true);
  }catch(e){ if(++fail>=2) link(false); }
}
$("w1").setAttribute("d",wavePath(2,0));$("w2").setAttribute("d",wavePath(2,2));
poll(); setInterval(poll,2000);
</script></body></html>
)rawliteral";

// ================== YARDIMCILAR ==================
String num(float v, int dec = 1) { return isnan(v) ? String("null") : String(v, dec); }

bool dsHatTesti() {
  pinMode(ONEWIRE_PIN, INPUT_PULLDOWN);
  delay(5);
  bool yuksek = digitalRead(ONEWIRE_PIN);
  pinMode(ONEWIRE_PIN, INPUT);
  return yuksek;
}

int ortanca(const int *a, int n) {          
  int t[64];
  for (int i = 0; i < n; i++) {
    int v = a[i], j = i;
    while (j > 0 && t[j - 1] > v) { t[j] = t[j - 1]; j--; }
    t[j] = v;
  }
  return t[n / 2];
}

void sensorleriOku() {
  nem = dht.readHumidity();
  sicaklik = dht.readTemperature();
  basinc = bmpBagli ? bmp.readPressure() / 100.0 : NAN;

  if (dsBagli) {
    float t = suSensor.getTempCByIndex(0);
    if (t == DEVICE_DISCONNECTED_C) { dsDurum = 3; suSicaklik = NAN; }   
    else if (t == 85.0)             { dsDurum = 4; suSicaklik = NAN; }   
    else                            { dsDurum = 0; suSicaklik = t; dsHata = 0; }
    if (dsDurum != 0 && ++dsHata >= 3) { dsBagli = false; dsHata = 0; } 
    else suSensor.requestTemperatures();
  } else {                                    
    bool hatYuksek = dsHatTesti();
    suSicaklik = NAN;
    suSensor.begin();
    dsBagli = suSensor.getDeviceCount() > 0;
    if (dsBagli) { dsDurum = 4; suSensor.requestTemperatures(); }
    else dsDurum = hatYuksek ? 2 : 1;
  }

  int burst[TB_BURST];
  for (int i = 0; i < TB_BURST; i++) {
    burst[i] = analogReadMilliVolts(TURBIDITY_PIN);
    delayMicroseconds(500);
  }
  int mv = ortanca(burst, TB_BURST);
  tbGecmis[tbIdx] = mv;
  tbIdx = (tbIdx + 1) % TB_GECMIS;
  if (tbSayi < TB_GECMIS) tbSayi++;
  int mvF = ortanca(tbGecmis, tbSayi);
  ham = mv;
  voltaj = mvF / 1000.0;
  turbYuzde = constrain((voltaj - TURB_BULANIK_V) / (TURB_BERRAK_V - TURB_BULANIK_V) * 100.0, 0, 100);

  if (isnan(sicaklik) || sicaklik <= isiEsikDegeri - ISI_HISTEREZIS) isiAlarm = false;
  else if (sicaklik > isiEsikDegeri) isiAlarm = true;
  digitalWrite(BUZZER_PIN, isiAlarm ? HIGH : LOW);
}

// MPU ayrı bir task'ta örneklenir: web/ultrasonik beklemeleri örneklemeyi durdurmaz.
// Wire1'i yalnızca bu task kullanır.
void dalgaGorevi(void *) {
  TickType_t son = xTaskGetTickCount();
  unsigned long pencere = millis();
  for (;;) {
    sensors_event_t a, g, t;
    if (mpu.getEvent(&a, &g, &t)) {
      float ivme = sqrt(a.acceleration.x * a.acceleration.x +
                        a.acceleration.y * a.acceleration.y +
                        a.acceleration.z * a.acceleration.z);
      if (ivme < ivmeMin) ivmeMin = ivme;
      if (ivme > ivmeMax) ivmeMax = ivme;
    }
    if (millis() - pencere >= 2000) {
      pencere = millis();
      float pp = (ivmeMax > ivmeMin) ? (ivmeMax - ivmeMin) : 0;
      if (pp < 0.8) pp = 0;
      dalga = pp * 6.0;
      ivmeMin = 1e9; ivmeMax = -1e9;
    }
    vTaskDelayUntil(&son, pdMS_TO_TICKS(50));
  }
}

float mesafeTek() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(3);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(15);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000);   
  sonUs = us;
  if (us == 0) return NAN;
  float ses = 331.3 + 0.606 * (isnan(sicaklik) ? 20.0 : sicaklik);   
  float cm = us * ses / 20000.0;                                       
  if (cm < 20 || cm > 600) return NAN;                                 
  return cm;
}

void mesafeOrnekle() {
  float v[3]; int n = 0;
  float ilk = mesafeTek();
  if (isnan(ilk)) { usHata++; return; }        
  usHata = 0;
  v[n++] = ilk;
  for (int i = 0; i < 2; i++) {
    delay(8);
    float x = mesafeTek();
    if (!isnan(x)) v[n++] = x;
  }
  for (int i = 0; i < n - 1; i++)
    for (int j = 0; j < n - 1 - i; j++)
      if (v[j] > v[j + 1]) { float t = v[j]; v[j] = v[j + 1]; v[j + 1] = t; }
  float m = v[n / 2];                          
  if (m < mMin) mMin = m;
  if (m > mMax) mMax = m;
  mToplam += m; mSayi++;
}

void mesafePencereKapat() {
  if (mSayi > 0) {
    mesafe = mToplam / mSayi;
    float pp = mMax - mMin;
    mesafeDalga = (pp < 1.0) ? 0 : pp;
  } else {
    mesafe = NAN; mesafeDalga = 0;
  }
  mMin = 1e9; mMax = -1e9; mToplam = 0; mSayi = 0;
}

String jsonUret() {
  time_t now = time(nullptr);
  bool alarm = isiAlarm;
  String j = "{";
  j += "\"t\":" + num(sicaklik) + ",";
  j += "\"h\":" + num(nem) + ",";
  j += "\"p\":" + num(basinc) + ",";
  j += "\"w\":" + (mpuBagli ? num((float)dalga) : String("null")) + ",";
  j += "\"sw\":" + num(suSicaklik) + ",";
  j += "\"dsd\":" + String(dsDurum) + ",";
  j += "\"d\":" + num(mesafe) + ",";
  j += "\"dw\":" + num(mesafeDalga) + ",";

  j += "\"lat\":" + String(dubaLat, 6) + ",";
  j += "\"lon\":" + String(dubaLon, 6) + ",";
  j += "\"gps\":" + String(gpsKonumGecerli ? "true" : "false") + ",";
  j += "\"gpsd\":" + String(gpsVeriVar ? "true" : "false") + ",";
  j += "\"sat\":" + String(uyduSayisi) + ",";

  j += "\"comp\":" + String(pusulaAci) + ",";

  j += "\"raw\":" + String(ham) + ",";
  j += "\"v\":" + String(voltaj, 2) + ",";
  j += "\"tb\":" + String(turbYuzde, 0) + ",";
  j += "\"esik\":" + String(isiEsikDegeri, 1) + ",";
  j += "\"alarm\":" + String(alarm ? "true" : "false") + ",";
  j += "\"epoch\":" + String((unsigned long)now) + ",";
  j += "\"tz\":" + String(gmtOffset_sec + daylightOffset_sec) + ",";
  j += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  j += "\"up\":" + String(millis() / 1000);
  j += "}";
  return j;
}

void jsonGonder(WiFiClient &c) {
  String j = jsonUret();
  c.println("HTTP/1.1 200 OK");
  c.println("Content-Type: application/json; charset=utf-8");
  c.println("Cache-Control: no-store");
  c.println("Connection: close");
  c.println();
  c.print(j);
}

// Geçmiş kaydı için kısa ölçüm paketi (dakikada bir saklanır)
String olcumJson() {
  String j = "{";
  j += "\"epoch\":" + String((unsigned long)time(nullptr)) + ",";
  j += "\"t\":" + num(sicaklik) + ",";
  j += "\"h\":" + num(nem) + ",";
  j += "\"p\":" + num(basinc) + ",";
  j += "\"sw\":" + num(suSicaklik) + ",";
  j += "\"d\":" + num(mesafe) + ",";
  j += "\"tb\":" + String(turbYuzde, 0) + ",";
  j += "\"w\":" + (mpuBagli ? num((float)dalga) : String("null")) + ",";
  j += "\"comp\":" + String(pusulaAci) + ",";
  j += "\"gps\":" + String(gpsKonumGecerli ? "true" : "false") + ",";
  j += "\"lat\":" + String(dubaLat, 6) + ",";
  j += "\"lon\":" + String(dubaLon, 6) + ",";
  j += "\"rssi\":" + String(WiFi.RSSI());
  j += "}";
  return j;
}

// NTP engelli ağlarda saati Firebase yanıtındaki "Date" başlığından alır (UTC).
bool saatiFirebasedenAl() {
  WiFiClientSecure istemci;
  istemci.setInsecure();
  HTTPClient http;
  if (!http.begin(istemci, String(FIREBASE_HOST) + "/.json?shallow=true")) return false;
  const char *basliklar[] = {"Date"};
  http.collectHeaders(basliklar, 1);
  http.setTimeout(8000);
  int kod = http.GET();
  bool ok = false;
  if (kod > 0 && http.hasHeader("Date")) {
    String d = http.header("Date");              // "Tue, 30 Dec 2026 16:13:15 GMT"
    int gun, yil, sa, dk, sn; char ay[4];
    if (sscanf(d.c_str(), "%*3s, %d %3s %d %d:%d:%d", &gun, ay, &yil, &sa, &dk, &sn) == 6) {
      const char *aylar = "JanFebMarAprMayJunJulAugSepOctNovDec";
      const char *pm = strstr(aylar, ay);
      if (pm) {
        int m = (int)(pm - aylar) / 3 + 1;
        int y = yil - (m <= 2 ? 1 : 0);
        int era = (y >= 0 ? y : y - 399) / 400;
        unsigned yoe = (unsigned)(y - era * 400);
        unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + gun - 1;
        unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        long gunSayisi = (long)era * 146097L + (long)doe - 719468L;
        struct timeval tv;
        tv.tv_sec = (time_t)(gunSayisi * 86400L + sa * 3600L + dk * 60L + sn);
        tv.tv_usec = 0;
        settimeofday(&tv, NULL);
        ok = true;
      }
    }
  }
  http.end();
  return ok;
}

// ---- Saatlik özet (haftalık/aylık grafikler için) ----
const char *AGR_AD[7] = {"t", "h", "p", "sw", "d", "tb", "w"};
float agrTop[7], agrMin[7], agrMax[7];
int agrSay[7];
unsigned long agrSaat = 0;          // şu an toplanan saat (epoch/3600)
String agrBekleyen = "";            // gönderilemeyen önceki saatin özeti
unsigned long agrBekleyenSaat = 0;

void agrSifirla() {
  for (int i = 0; i < 7; i++) { agrTop[i] = 0; agrSay[i] = 0; agrMin[i] = 1e9; agrMax[i] = -1e9; }
}
void agrEkle() {
  float v[7] = {sicaklik, nem, basinc, suSicaklik, mesafe, turbYuzde, (float)dalga};
  for (int i = 0; i < 7; i++) {
    if (isnan(v[i])) continue;
    agrTop[i] += v[i]; agrSay[i]++;
    if (v[i] < agrMin[i]) agrMin[i] = v[i];
    if (v[i] > agrMax[i]) agrMax[i] = v[i];
  }
}
String agrJson(unsigned long saatBasi) {
  String j = "{\"epoch\":" + String(saatBasi);
  for (int i = 0; i < 7; i++) {
    if (agrSay[i] == 0) continue;
    j += ",\"" + String(AGR_AD[i]) + "\":" + String(agrTop[i] / agrSay[i], 1);
    j += ",\"" + String(AGR_AD[i]) + "_min\":" + String(agrMin[i], 1);
    j += ",\"" + String(AGR_AD[i]) + "_max\":" + String(agrMax[i], 1);
  }
  return j + "}";
}
bool agrVarMi() { for (int i = 0; i < 7; i++) if (agrSay[i] > 0) return true; return false; }

// Firebase'e PUT atar, HTTP kodunu döndürür
int firebasePut(const String &yol, const String &govde) {
  WiFiClientSecure istemci;
  istemci.setInsecure();
  HTTPClient http;
  String url = String(FIREBASE_HOST) + yol + ".json";
  if (strlen(FIREBASE_AUTH) > 0) url += String("?auth=") + FIREBASE_AUTH;
  if (!http.begin(istemci, url)) return -100;
  http.setTimeout(8000);
  http.addHeader("Content-Type", "application/json");
  int kod = http.PUT(govde);
  http.end();
  return kod;
}

// Verileri 5 sn'de bir Firebase Realtime Database'e yazar (/duba/son).
// Ayrı task'ta çalışır, HTTPS beklemesi ana döngüyü durdurmaz.
void bulutGorevi(void *) {
  unsigned long sonBasari = millis();
  unsigned long sonGecmis = 0;
  bool ilk = true;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(5000));
    if (WiFi.status() != WL_CONNECTED) { sonBasari = millis(); continue; }
    // Saat yoksa (NTP engelli olabilir) Firebase'den al
    if (time(nullptr) < 100000) {
      if (saatiFirebasedenAl()) Serial.println("[Bulut] Saat Firebase'den alindi");
      else { Serial.println("[Bulut] Saat alinamadi, tekrar denenecek"); sonBasari = millis(); continue; }
    }
    // Saat var ama 3 dk boyunca hiç yazılamadıysa kartı yeniden başlat
    if (millis() - sonBasari > 180000UL) {
      Serial.printf("[Bulut] 3 dk yazilamadi, yeniden baslatiliyor. Bos bellek: %u\n", ESP.getFreeHeap());
      delay(200);
      ESP.restart();
    }

    // Saatlik özet toplama
    unsigned long sa = (unsigned long)time(nullptr) / 3600UL;
    if (agrSaat == 0) { agrSaat = sa; agrSifirla(); }
    if (sa != agrSaat) {
      if (agrVarMi() && agrBekleyen.length() == 0) {
        agrBekleyenSaat = agrSaat * 3600UL;
        agrBekleyen = agrJson(agrBekleyenSaat);
      }
      agrSaat = sa; agrSifirla();
    }
    agrEkle();
    if (agrBekleyen.length() > 0) {
      int ka = firebasePut("/duba/saatlik/" + String(agrBekleyenSaat), agrBekleyen);
      if (ka == 200) { agrBekleyen = ""; Serial.println("[Bulut] Saatlik ozet kaydedildi"); }
      else Serial.printf("[Bulut] saatlik hata: %d\n", ka);
    }

    // 1) Anlık değer: /duba/son
    int kod = firebasePut("/duba/son", jsonUret());
    if (kod == 200) {
      sonBasari = millis();
      if (ilk) { Serial.println("[Bulut] Ilk yazma basarili"); ilk = false; }
    } else Serial.printf("[Bulut] son hata: %d  bos bellek: %u\n", kod, ESP.getFreeHeap());

    // 2) Geçmiş kaydı: dakikada bir /duba/olcumler/<epoch>
    if (kod == 200 && (sonGecmis == 0 || millis() - sonGecmis >= 60000UL)) {
      int k2 = firebasePut("/duba/olcumler/" + String((unsigned long)time(nullptr)), olcumJson());
      if (k2 == 200) { sonGecmis = millis(); Serial.println("[Bulut] Olcum kaydedildi"); }
      else Serial.printf("[Bulut] olcum hata: %d\n", k2);
    }
  }
}

void sayfaGonder(WiFiClient &c) {
  c.println("HTTP/1.1 200 OK");
  c.println("Content-Type: text/html; charset=utf-8");
  c.println("Connection: close");
  c.println();
  c.print(PAGE);
}

void istemciyiIsle() {
  WiFiClient client = server.available();
  if (!client) return;

  client.setTimeout(1000);
  String istek = client.readStringUntil('\n');   
  unsigned long bas = millis();
  while (client.connected() && millis() - bas < 500) {
    if (!client.available()) { delay(1); continue; }
    String satir = client.readStringUntil('\n');
    if (satir == "\r" || satir.length() == 0) break;
  }

  if (istek.startsWith("GET /api/data")) jsonGonder(client);
  else if (istek.startsWith("GET /api/settime")) {
    int i = istek.indexOf("e=");
    if (i > 0 && time(nullptr) < 100000) {   // saat zaten geçerliyse değiştirme
      struct timeval tv;
      tv.tv_sec = (time_t)strtoul(istek.c_str() + i + 2, NULL, 10);
      tv.tv_usec = 0;
      settimeofday(&tv, NULL);
    }
    client.println("HTTP/1.1 200 OK");
    client.println("Connection: close");
    client.println();
  }
  else if (istek.startsWith("GET / ") || istek.startsWith("GET /index")) sayfaGonder(client);
  else {
    client.println("HTTP/1.1 404 Not Found");
    client.println("Connection: close");
    client.println();
  }
  client.flush();
  client.stop();
}

void agKontrol() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!sunucuBasladi) {
      Serial.print("\nWi-Fi baglandi! Adres: http://");
      Serial.println(WiFi.localIP());
      configTime(gmtOffset_sec, daylightOffset_sec, ntpServer, "time.google.com", "time.cloudflare.com");
      server.begin();
      sunucuBasladi = true;
    }
  } else if (millis() - sonWifiDeneme > 10000) {
    sonWifiDeneme = millis();
    Serial.println("[Wi-Fi] Baglanti yok, yeniden deneniyor...");
    WiFi.disconnect();
    WiFi.begin(ssid, password);
  }
}

// ================== SETUP / LOOP ==================
void setup() {
  Serial.begin(115200);

  gpsSerial.setRxBufferSize(1024);                       
  gpsSerial.begin(9600, SERIAL_8N1, 16, 17);  // RX=16 (GPS TX), TX=17 (GPS RX)

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  dht.begin();
  pinMode(TURBIDITY_PIN, INPUT);
  analogSetPinAttenuation(TURBIDITY_PIN, ADC_11db);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  suSensor.begin();
  suSensor.setWaitForConversion(false);
  dsBagli = suSensor.getDeviceCount() > 0;
  if (dsBagli) suSensor.requestTemperatures();

  Wire.begin();
  if (bmp.begin()) bmpBagli = true;
  pusulaBaslat();

  Wire1.begin(MPU_SDA_PIN, MPU_SCL_PIN);
  if (mpu.begin(0x68, &Wire1)) {
    mpuBagli = true;
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    xTaskCreatePinnedToCore(dalgaGorevi, "dalga", 4096, NULL, 2, NULL, 1);
  }

  Serial.print("\nWi-Fi'ye baglaniliyor: ");
  Serial.println(ssid);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    delay(500);
    Serial.print(".");
  }
  agKontrol();
  sensorleriOku();
  xTaskCreatePinnedToCore(bulutGorevi, "bulut", 16384, NULL, 1, NULL, 0);
}

void loop() {
  unsigned long now = millis();

  // GPS
  while (gpsSerial.available() > 0) gps.encode(gpsSerial.read());
  gpsKonumGecerli = gps.location.isValid() && gps.location.age() < 5000;
  if (gpsKonumGecerli) {
    dubaLat = gps.location.lat();
    dubaLon = gps.location.lng();
  }
  uyduSayisi = gps.satellites.isValid() ? gps.satellites.value() : 0;
  static uint32_t sonKarakter = 0;
  static unsigned long sonGpsVeri = 0;
  if (gps.charsProcessed() != sonKarakter) {
    sonKarakter = gps.charsProcessed();
    sonGpsVeri = now;
  }
  gpsVeriVar = sonKarakter > 20 && now - sonGpsVeri < 3000;                

  if (now - sonPusula >= 500) {                          
    sonPusula = now;
    pusulaOku();
  }

  unsigned long ultraAralik = (usHata >= 5) ? 2000 : 250;
  if (now - sonUltra >= ultraAralik) {
    sonUltra = now;
    mesafeOrnekle();
  }
  if (now - sonUltraP >= 2000) {
    sonUltraP = now;
    mesafePencereKapat();
  }

  if (now - sonOkuma >= 2000) {                          
    sonOkuma = now;
    sensorleriOku();
  }

  agKontrol();
  if (sunucuBasladi && WiFi.status() == WL_CONNECTED) istemciyiIsle();
}