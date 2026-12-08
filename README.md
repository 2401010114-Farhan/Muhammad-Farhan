# BLUEFIRE Control System — Team 19

Sistem kendali robot pencari titik panas (*hotspot*) berbasis IoT yang terdiri dari **Web Control Dashboard**, **ESP32 Main Controller** (penggerak motor, lengan capit servo, sensor suhu inframerah, RTC, & data logger SD Card), serta **ESP32-CAM Live Monitor** untuk pemantauan visual *real-time*.

---

## Arsitektur & Fitur Sistem

1. **Web Dashboard (`dashboard/index.html`)**
   - Kontrol navigasi robot (*Maju, Mundur, Kiri, Kanan, Emergency Stop*) dengan sistem *hold-to-move* dan *auto-stop* saat layar/tab tidak aktif.
   - Pengaturan 3 mode kecepatan motor (**Pelan, Sedang, Cepat**).
   - Kontrol sudut servo **Capit** (`0°–75°`) dan **Lengan Angkat** (`15°–115°`).
   - Pemantauan suhu objek, waktu RTC, status penyimpanan microSD, grafik suhu *real-time*, serta notifikasi pengiriman status *hotspot* (`>= 45.0°C`).

2. **ESP32 Main Controller (`firmware_esp32/firmware_esp32.ino`)**
   - Arsitektur *dual-core* FreeRTOS: **Core 0** menangani *Server-Sent Events (SSE)* Firebase tanpa *blocking* serta pencatatan telemetri; **Core 1** fokus penuh mengeksekusi motor DC dan servo secara instan.
   - Konfigurasi jaringan fleksibel menggunakan **WiFiManager** (AP Portal: `BLUEFIRE-TEAM19`).
   - Pengiriman otomatis status `{"hotspot":true}` ke server misi apabila suhu objek MLX90614 terdeteksi `>= 45.0°C`.
   - Pencatatan riwayat suhu berkala ke dalam file CSV (`/suhu1.csv`, dst.) pada kartu microSD.

3. **ESP32-CAM Live Monitor (`firmware_esp32_cam/firmware_esp32_cam.ino`)**
   - *Live video streaming* MJPEG melalui port `81` (`/stream`) dengan dukungan deteksi otomatis PSRAM.
   - Antarmuka web bawaan (port `80`) dengan kontrol LED Flash, resolusi kamera (QVGA hingga UXGA), rotasi/mirror/flip layar, *brightness*, *contrast*, dan kualitas JPEG.

---

## Struktur Repositori

```text
├── dashboard/
│   └── index.html              # Antarmuka web kontrol robot & telemetri
├── firmware_esp32/
│   └── firmware_esp32.ino      # Program utama mikrokontroler ESP32
├── firmware_esp32_cam/
│   └── firmware_esp32_cam.ino  # Program kamera & stream server ESP32-CAM
└── README.md                   # Dokumentasi proyek
```

---

## Kebutuhan Perangkat Keras & Library

### Perangkat Keras
- **ESP32 DevKit** + Driver Motor DC (L298N/sejenisnya) + 2x Motor Servo
- **Sensor & Modul:** MLX90614 (I2C), RTC DS3231 (I2C), Modul MicroSD (SPI)
- **ESP32-CAM (AI-Thinker)** + Modul FTDI / Downloader

### Pemetaan Pin ESP32 Utama
| Komponen | Pin ESP32 |
| :--- | :--- |
| Motor Kiri (ENA, IN1, IN2) | GPIO 33, 25, 26 |
| Motor Kanan (ENB, IN3, IN4) | GPIO 12, 27, 14 |
| Servo Capit & Servo Angkat | GPIO 17, GPIO 16 |
| I2C (MLX90614 & RTC DS3231) | SDA: GPIO 21, SCL: GPIO 22 |
| MicroSD Card (CS) | GPIO 5 (SPI Default) |

### Library Arduino IDE (untuk `firmware_esp32`)
Instal library berikut melalui **Library Manager** di Arduino IDE:
- `WiFiManager` (by tzapu)
- `Adafruit MLX90614 Library`
- `RTClib` (by Adafruit)
- `ESP32Servo`

*(Untuk `firmware_esp32_cam`, cukup gunakan board package **esp32 by Espressif Systems** tanpa library eksternal tambahan).*

---

## Cara Menjalankan Sistem

### 1. Menjalankan ESP32 Main Controller
1. Buka `firmware_esp32/firmware_esp32.ino` di Arduino IDE, pilih board **ESP32 Dev Module**, lalu klik **Upload**.
2. Saat pertama kali menyala tanpa jaringan tersimpan, sambungkan ponsel/laptop ke hotspot WiFi **`BLUEFIRE-TEAM19`** dan masukkan kredensial WiFi yang terhubung ke internet.
3. Setelah terhubung, ESP32 akan otomatis mendengarkan perintah kontrol dari Firebase dan mengirimkan data telemetri suhu setiap 1 detik.

### 2. Menjalankan ESP32-CAM
1. Buka `firmware_esp32_cam/firmware_esp32_cam.ino` di Arduino IDE.
2. Sesuaikan nama dan kata sandi WiFi pada bagian `ROUTER_SSID` dan `ROUTER_PASS` (atau isi `AP_SSID` jika ingin menggunakan mode hotspot langsung dari ESP32-CAM).
3. Pilih board **AI Thinker ESP32-CAM**, lalu klik **Upload**.
4. Buka **Serial Monitor** (baudrate `115200`) untuk melihat alamat IP ESP32-CAM (contoh: `http://192.168.x.x`), lalu akses IP tersebut melalui browser untuk melihat tampilan kamera.

### 3. Membuka Dashboard Kontrol
1. Buka file `dashboard/index.html` langsung di browser (Chrome/Edge/Safari pada laptop maupun ponsel) atau melalui layanan *hosting* statis (seperti GitHub Pages).
2. Pastikan indikator status di pojok kiri atas berubah menjadi **`SERVER ONLINE`**.
3. Gunakan tombol navigasi, pengatur kecepatan, dan tombol capit/lengan untuk mengendalikan robot secara *real-time*.
