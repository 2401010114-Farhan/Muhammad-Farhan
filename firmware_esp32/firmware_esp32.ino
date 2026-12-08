#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <RTClib.h>
#include <Adafruit_MLX90614.h>
#include <ESP32Servo.h>

// ================= 1. FIREBASE MILIK DOSEN/PANITIA (SESUAI REFERENSI) =================
const char* firebaseURL =
  "https://garudaoperationiot-default-rtdb.asia-southeast1.firebasedatabase.app/missions/team19.json";

const unsigned long HOTSPOT_JEDA_MS    = 1000;
const float         SUHU_KIRIM_HOTSPOT = 45.0; // hotspot hanya dikirim kalau suhu objek MLX >= 45 C

// ================= 2. FIREBASE MILIK ANDA (SSE STREAMING CEPAT) =================
const char* myFirebaseHost      = "bluefire-e512f-default-rtdb.asia-southeast1.firebasedatabase.app";
const char* controlStreamPath   = "/bluefire/control.json";
const String telemetryServerURL = "https://bluefire-e512f-default-rtdb.asia-southeast1.firebasedatabase.app/bluefire/telemetry.json";

// ================= PIN MOTOR DC =================
const int ENA = 33;
const int IN1 = 25;
const int IN2 = 26;

const int ENB = 12;
const int IN3 = 27;
const int IN4 = 14;

const int PWM_CH_KIRI  = 4;
const int PWM_CH_KANAN = 5;

// ================= PIN SERVO & SD =================
#define PIN_SERVO_CAPIT  17
#define PIN_SERVO_ANGKAT 16
#define SD_CS            5

// ================= OBJEK =================
Adafruit_MLX90614 mlx = Adafruit_MLX90614();
RTC_DS3231 rtc;
Servo servoCapit;
Servo servoAngkat;

bool mlxOK = false;
bool rtcOK = false;
bool sdOK  = false;
bool motorJalan = false;
String logFile = "";

volatile float suhuObjek = NAN;

volatile int hsStatus = 0;          // 0 = belum mengirim, 1 = terkirim, 2 = gagal
volatile unsigned long hsCount = 0; // jumlah pengiriman hotspot yang berhasil

int posCapit  = 0;
int posAngkat = 115;

volatile char serverCmd       = 'S';
volatile int  serverCapit     = 0;
volatile int  serverAngkat    = 115;
volatile int  serverSpeedMode = 3; // 1: Pelan, 2: Sedang, 3: Cepat
volatile bool streamConnected = false;

char lastAppliedCmd   = 0;
int  lastAppliedSpeed = -1;

// ================= FUNGSI MOTOR & LEVEL KECEPATAN =================
void setPWM(int kiri, int kanan) {
  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    ledcWrite(ENA, kiri);
    ledcWrite(ENB, kanan);
  #else
    ledcWrite(PWM_CH_KIRI, kiri);
    ledcWrite(PWM_CH_KANAN, kanan);
  #endif
}

int getSpeedKiri() {
  if (serverSpeedMode == 1) return 150;
  if (serverSpeedMode == 2) return 195;
  return 240; // Mode 3 (Cepat)
}

int getSpeedKanan() {
  if (serverSpeedMode == 1) return 160;
  if (serverSpeedMode == 2) return 210;
  return 255; // Mode 3 (Cepat)
}

int getSpeedBelok() {
  if (serverSpeedMode == 1) return 145;
  if (serverSpeedMode == 2) return 175;
  return 190; // Mode 3 (Cepat)
}

void maju() {
  motorJalan = true;
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  setPWM(getSpeedKiri(), getSpeedKanan());
}

void mundur() {
  motorJalan = true;
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
  setPWM(getSpeedKiri(), getSpeedKanan());
}

void kiri() {
  motorJalan = true;
  digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  int spd = getSpeedBelok();
  setPWM(spd, spd);
}

void kanan() {
  motorJalan = true;
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH);
  int spd = getSpeedBelok();
  setPWM(spd, spd);
}

void berhenti() {
  motorJalan = false;
  setPWM(0, 0);
  digitalWrite(IN1, LOW); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW); digitalWrite(IN4, LOW);
}

// ================= HOTSPOT -> FIREBASE DOSEN (PERSIS PROGRAM REFERENSI) =================
void kirimDataHotspot() {
  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.setTimeout(2000);
    http.begin(firebaseURL);
    http.addHeader("Content-Type", "application/json");
    String data = "{\"hotspot\":true}";

    int httpResponseCode = http.PATCH(data);
    hsStatus = (httpResponseCode >= 200 && httpResponseCode < 300) ? 1 : 2;
    if (hsStatus == 1) hsCount++;

    if (httpResponseCode > 0) {
      Serial.print("HTTP Response: ");
      Serial.println(httpResponseCode);
      Serial.println("Hotspot berhasil dikirim!");
      Serial.println(http.getString());
    } else {
      Serial.print("Gagal mengirim data: ");
      Serial.println(httpResponseCode);
    }

    http.end();
  } else {
    Serial.println("WiFi tidak terhubung!");
  }
}

void taskHotspot(void* param) {
  for (;;) {
    float suhu = suhuObjek;
    if (mlxOK && !isnan(suhu) && suhu >= SUHU_KIRIM_HOTSPOT) {
      kirimDataHotspot();
    } else {
      hsStatus = 0;
    }
    vTaskDelay(pdMS_TO_TICKS(HOTSPOT_JEDA_MS));
  }
}

// ================= WAKTU & SD (DIJALANKAN DI CORE 0 AGAR TIDAK MENAHAN MOTOR) =================
String getJam() {
  if (!rtcOK) return String(millis() / 1000) + "s";
  DateTime now = rtc.now();
  if (now.year() < 2020) return String(millis() / 1000) + "s";
  char buf[12];
  snprintf(buf, sizeof(buf), "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
  return String(buf);
}

void initSD() {
  if (!SD.begin(SD_CS, SPI, 4000000)) return;
  int i = 1;
  while (SD.exists("/suhu" + String(i) + ".csv")) i++;
  logFile = "/suhu" + String(i) + ".csv";
  File f = SD.open(logFile, FILE_WRITE);
  if (f) {
    f.println("Jam,Suhu_C");
    f.close();
    sdOK = true;
  }
}

void simpanSD(float suhu) {
  if (!sdOK || isnan(suhu)) return;
  File f = SD.open(logFile, FILE_APPEND);
  if (f) {
    f.print(getJam());
    f.print(",");
    f.println(suhu, 2);
    f.close();
  }
}

int ambilNilaiIntJSON(const String &json, const String &key, int defaultVal) {
  int idx = json.indexOf("\"" + key + "\":");
  if (idx == -1) return defaultVal;
  int start = idx + key.length() + 3;
  int end = start;
  while (end < json.length() && (isDigit(json[end]) || json[end] == '-')) end++;
  if (end == start) return defaultVal;
  return json.substring(start, end).toInt();
}

char ambilCmdJSON(const String &json) {
  int idx = json.indexOf("\"cmd\":\"");
  if (idx == -1) return 0;
  int pos = idx + 7;
  if (pos < json.length()) return json[pos];
  return 0;
}

// ================= TASK 1 (CORE 0 - PRIORITAS TERTINGGI): SSE STREAM TANPA BLOCKING =================
void taskStreamControlCore0(void *pvParameters) {
  WiFiClientSecure streamClient;
  streamClient.setInsecure();
  streamClient.setNoDelay(true);

  char sseLine[384];
  int sseIdx = 0;

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      streamConnected = false;
      serverCmd = 'S';
      sseIdx = 0;
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }

    if (!streamClient.connected()) {
      streamConnected = false;
      serverCmd = 'S';
      sseIdx = 0;
      if (streamClient.connect(myFirebaseHost, 443)) {
        streamClient.print(String("GET ") + controlStreamPath + " HTTP/1.1\r\n" +
                           "Host: " + myFirebaseHost + "\r\n" +
                           "Accept: text/event-stream\r\n" +
                           "Connection: keep-alive\r\n\r\n");
        streamConnected = true;
      } else {
        vTaskDelay(pdMS_TO_TICKS(200));
        continue;
      }
    }

    // Baca byte langsung tanpa readStringUntil() agar 0 ms timeout delay
    while (streamClient.available()) {
      char ch = (char)streamClient.read();
      if (ch == '\n') {
        sseLine[sseIdx] = '\0';
        if (sseIdx > 0 && sseLine[sseIdx - 1] == '\r') {
          sseLine[sseIdx - 1] = '\0';
        }
        sseIdx = 0;

        if (strncmp(sseLine, "data:", 5) == 0) {
          String json = String(sseLine + 5);
          json.trim();
          if (json != "null" && json.length() > 2) {
            char c = ambilCmdJSON(json);
            if (c != 0) serverCmd = c;
            if (json.indexOf("\"capit\":") != -1) {
              serverCapit = constrain(ambilNilaiIntJSON(json, "capit", serverCapit), 0, 75);
            }
            if (json.indexOf("\"angkat\":") != -1) {
              serverAngkat = constrain(ambilNilaiIntJSON(json, "angkat", serverAngkat), 15, 115);
            }
            if (json.indexOf("\"speed\":") != -1) {
              serverSpeedMode = constrain(ambilNilaiIntJSON(json, "speed", serverSpeedMode), 1, 3);
            }
          }
        }
      } else if (sseIdx < (int)sizeof(sseLine) - 1) {
        sseLine[sseIdx++] = ch;
      }
    }

    vTaskDelay(1); // 1 tick (~1 ms) polling agar respon tombol instan
  }
}

// ================= TASK 2 (CORE 0): BACA SUHU MLX, SIMPAN SD & TELEMETRI =================
void taskTelemetryCore0(void *pvParameters) {
  unsigned long lastSensorRead    = 0;
  unsigned long lastSdSave        = 0;
  unsigned long lastTelemetriPush = 0;

  for (;;) {
    unsigned long now = millis();

    // 1. Baca suhu MLX90614 tiap 1 detik di Core 0 (tidak mengganggu motor di Core 1)
    if (now - lastSensorRead >= 1000) {
      lastSensorRead = now;
      if (!mlxOK) mlxOK = mlx.begin();
      if (mlxOK) {
        float t = mlx.readObjectTempC();
        if (!isnan(t) && t > -40 && t < 380) suhuObjek = t;
        Serial.printf("Suhu Objek: %.2f C\n", (float)suhuObjek);
      }
    }

    // 2. Simpan ke microSD tiap 3 detik di Core 0 (tidak membuat motor tersendat)
    if (now - lastSdSave >= 3000) {
      lastSdSave = now;
      simpanSD(suhuObjek);
    }

    // 3. Push telemetri ke dashboard Anda tiap 1 detik
    if (WiFi.status() == WL_CONNECTED && (now - lastTelemetriPush >= 1000)) {
      lastTelemetriPush = now;
      float t = suhuObjek;
      String sdNama = sdOK ? logFile.substring(1) : "NO";
      bool hotspotAktif  = (mlxOK && !isnan(t) && t >= SUHU_KIRIM_HOTSPOT);
      bool dosenTerkirim = (hsStatus == 1);

      String teleJson = "{";
      teleJson += "\"suhu\":" + (isnan(t) ? String("0.0") : String(t, 2)) + ",";
      teleJson += "\"jam\":\"" + getJam() + "\",";
      teleJson += "\"sd\":\"" + sdNama + "\",";
      teleJson += "\"hotspot\":" + String(hotspotAktif ? "true" : "false") + ",";
      teleJson += "\"dosen\":" + String(dosenTerkirim ? "true" : "false");
      teleJson += "}";

      HTTPClient httpTele;
      httpTele.setTimeout(1500);
      if (httpTele.begin(telemetryServerURL)) {
        httpTele.addHeader("Content-Type", "application/json");
        httpTele.PUT(teleJson);
        httpTele.end();
      }
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 0, 0)
    ledcAttachChannel(ENA, 1000, 8, PWM_CH_KIRI);
    ledcAttachChannel(ENB, 1000, 8, PWM_CH_KANAN);
  #else
    ledcSetup(PWM_CH_KIRI, 1000, 8);
    ledcSetup(PWM_CH_KANAN, 1000, 8);
    ledcAttachPin(ENA, PWM_CH_KIRI);
    ledcAttachPin(ENB, PWM_CH_KANAN);
  #endif
  berhenti();

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  servoCapit.setPeriodHertz(50);
  servoAngkat.setPeriodHertz(50);
  servoCapit.attach(PIN_SERVO_CAPIT, 500, 2400);
  servoAngkat.attach(PIN_SERVO_ANGKAT, 500, 2400);
  servoCapit.write(posCapit);
  servoAngkat.write(posAngkat);

  Wire.begin(21, 22);
  rtcOK = rtc.begin();
  if (rtcOK && rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  mlxOK = mlx.begin();
  Serial.println(mlxOK ? "MLX90614 OK" : "MLX90614 GAGAL");

  initSD();

  WiFi.mode(WIFI_STA);
  WiFiManager wm;
  wm.setConfigPortalTimeout(180);

  if (!wm.autoConnect("BLUEFIRE-TEAM19")) {
    delay(2000);
    ESP.restart();
  }

  WiFi.setSleep(false);
  Serial.println("\nWiFi Terhubung! IP: " + WiFi.localIP().toString());

  // Task SSE Stream diberi prioritas tertinggi (3) agar gerak robot 0 delay
  xTaskCreatePinnedToCore(taskStreamControlCore0, "SSEStream", 8192, NULL, 3, NULL, 0);
  xTaskCreatePinnedToCore(taskHotspot, "hotspot", 10240, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(taskTelemetryCore0, "TelePush", 8192, NULL, 1, NULL, 0);
}

// ================= LOOP CORE 1 (100% KHUSUS EKSEKUSI MOTOR & SERVO) =================
void loop() {
  char cmdAktif = streamConnected ? serverCmd : 'S';
  int  spdAktif = serverSpeedMode;

  if (cmdAktif != lastAppliedCmd || spdAktif != lastAppliedSpeed) {
    lastAppliedCmd   = cmdAktif;
    lastAppliedSpeed = spdAktif;
    switch (cmdAktif) {
      case 'F': maju(); break;
      case 'B': mundur(); break;
      case 'R': kiri(); break;
      case 'L': kanan(); break;
      default:  berhenti(); break;
    }
  }

  if (serverCapit != posCapit) {
    posCapit = serverCapit;
    servoCapit.write(posCapit);
  }
  if (serverAngkat != posAngkat) {
    posAngkat = serverAngkat;
    servoAngkat.write(posAngkat);
  }
}
