
#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>
#include "esp_wifi.h"
#include "esp_http_server.h"
#include <WebServer.h>

// =====================================================
// KONFIGURASI WIFI ROUTER
// =====================================================

// Isi SSID dan password router.
// Kosongkan jika ingin menggunakan hotspot ESP32-CAM.

const char* ROUTER_SSID = "bluefire";
const char* ROUTER_PASS = "2401010114";

// Hotspot cadangan ESP32-CAM
const char* AP_SSID = "";
const char* AP_PASS = "";

// =====================================================
// PIN KAMERA AI THINKER ESP32-CAM
// =====================================================

#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

#define FLASH_GPIO_NUM     4

// =====================================================
// PENGATURAN STREAM
// =====================================================

#define STREAM_PORT       81

#define CAMERA_XCLK       10000000
#define DEFAULT_QUALITY   25

// =====================================================
// OBJEK SERVER
// =====================================================

WebServer server(80);

httpd_handle_t stream_httpd = NULL;

// =====================================================
// VARIABEL GLOBAL
// =====================================================

bool cameraReady = false;
bool flashState = false;
bool usePSRAM = false;

int currentQuality = DEFAULT_QUALITY;
int currentBrightness = 0;
int currentContrast = 0;

framesize_t currentFrameSize = FRAMESIZE_QVGA;

// =====================================================
// HALAMAN DASHBOARD
// =====================================================

const char INDEX_HTML[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html lang="id">

<head>

<meta charset="UTF-8">

<meta name="viewport"
content="width=device-width, initial-scale=1.0">

<title>ESP32-CAM Monitor</title>

<style>

* {
    box-sizing: border-box;
}

body {
    margin: 0;
    background: #10151c;
    color: white;
    font-family: Arial, sans-serif;
    overflow: hidden;
}

.topbar {
    width: 100%;
    height: 58px;
    background: #1b2531;
    display: flex;
    align-items: center;
    justify-content: space-between;
    padding: 0 15px;
    border-bottom: 1px solid #344252;
    position: relative;
    z-index: 20;
}

.brand {
    font-size: 17px;
    font-weight: bold;
}

.top-buttons {
    display: flex;
    gap: 8px;
}

button {
    border: none;
    border-radius: 7px;
    padding: 10px 14px;
    background: #293747;
    color: white;
    font-size: 13px;
    cursor: pointer;
}

button:hover {
    background: #3a5069;
}

.main {
    width: 100%;
    height: calc(100vh - 58px);
    padding: 8px;
}

.camera-container {
    width: 100%;
    height: 100%;
    background: #000;
    border-radius: 8px;
    overflow: hidden;
    display: flex;
    align-items: center;
    justify-content: center;
    position: relative;
}

#camera {
    width: 100%;
    height: 100%;
    object-fit: contain;
    transform-origin: center center;
}

.status {
    position: absolute;
    bottom: 10px;
    left: 10px;
    background: rgba(0,0,0,0.65);
    padding: 7px 10px;
    border-radius: 5px;
    font-size: 12px;
    color: #00ff9d;
    z-index: 2;
}

.dropdown {
    display: none;
    position: absolute;
    right: 12px;
    top: 62px;
    width: 280px;
    max-height: calc(100vh - 80px);
    overflow-y: auto;
    background: #1b2531;
    border: 1px solid #3a4858;
    border-radius: 10px;
    padding: 15px;
    z-index: 30;
    box-shadow: 0 8px 25px rgba(0,0,0,0.5);
}

.dropdown.show {
    display: block;
}

.section-title {
    font-size: 13px;
    font-weight: bold;
    color: #7db7ff;
    margin-top: 12px;
    margin-bottom: 8px;
}

.control-row {
    display: flex;
    gap: 6px;
    margin-bottom: 8px;
}

.control-row button {
    flex: 1;
}

select,
input[type=range] {
    width: 100%;
    margin: 6px 0 12px;
}

select {
    background: #293747;
    color: white;
    border: 1px solid #46576b;
    padding: 9px;
    border-radius: 6px;
}

label {
    font-size: 12px;
    color: #d5dce5;
}

.value {
    color: #00d9ff;
    float: right;
}

.close-btn {
    background: #a83232;
    width: 100%;
    margin-top: 8px;
}

.primary {
    background: #1769aa;
}

@media(max-width:600px) {

    .topbar {
        height: 52px;
        padding: 0 8px;
    }

    .brand {
        font-size: 13px;
    }

    .main {
        height: calc(100vh - 52px);
        padding: 4px;
    }

    button {
        padding: 9px 10px;
        font-size: 12px;
    }

    .dropdown {
        top: 56px;
        right: 6px;
        width: 270px;
    }

}

</style>

</head>

<body>

<div class="topbar">

    <div class="brand">
        ESP32-CAM MONITOR
    </div>

    <div class="top-buttons">

        <button onclick="toggleSettings()">
            Pengaturan
        </button>

        <button onclick="toggleMenu()">
            ESPCAM ▾
        </button>

    </div>

</div>

<div class="main">

    <div class="camera-container" id="cameraBox">

        <img id="camera" src="">

        <div class="status" id="status">
            Menghubungkan kamera...
        </div>

    </div>

</div>

<!-- MENU ESPCAM -->

<div class="dropdown" id="menu">

    <div class="section-title">
        KONTROL FLASH
    </div>

    <div class="control-row">

        <button class="primary" onclick="setFlash(1)">
            Flash ON
        </button>

        <button onclick="setFlash(0)">
            Flash OFF
        </button>

    </div>

    <div class="section-title">
        RESOLUSI KAMERA
    </div>

    <select id="resolution" onchange="setResolution()">

        <option value="5">QVGA 320x240</option>
        <option value="8">VGA 640x480</option>
        <option value="9">SVGA 800x600</option>
        <option value="10">XGA 1024x768</option>
        <option value="11">HD 1280x720</option>
        <option value="12">SXGA 1280x1024</option>
        <option value="13">UXGA 1600x1200</option>

    </select>

    <div class="section-title">
        ROTASI KAMERA
    </div>

    <div class="control-row">

        <button onclick="rotate(-90)">
            ↶ 90°
        </button>

        <button onclick="rotate(90)">
            ↷ 90°
        </button>

    </div>

    <div class="control-row">

        <button onclick="setRotation(0)">
            0°
        </button>

        <button onclick="setRotation(180)">
            180°
        </button>

        <button onclick="setRotation(270)">
            270°
        </button>

    </div>

    <label>
        Sudut rotasi
        <span class="value" id="rotationValue">0°</span>
    </label>

    <input type="range"
    id="rotationSlider"
    min="0"
    max="360"
    value="0"
    oninput="sliderRotation()">

    <div class="section-title">
        MIRROR DAN FLIP
    </div>

    <div class="control-row">

        <button onclick="toggleMirror()" id="mirrorBtn">
            Mirror OFF
        </button>

        <button onclick="toggleFlip()" id="flipBtn">
            Flip OFF
        </button>

    </div>

    <div class="section-title">
        TAMPILAN
    </div>

    <div class="control-row">

        <button onclick="fullscreenCamera()">
            Fullscreen
        </button>

        <button onclick="resetView()">
            Reset Tampilan
        </button>

    </div>

    <button class="close-btn" onclick="toggleMenu()">
        Tutup Menu
    </button>

</div>

<!-- MENU PENGATURAN -->

<div class="dropdown" id="settings">

    <div class="section-title">
        PENGATURAN KAMERA
    </div>

    <label>
        Brightness
        <span class="value" id="brightnessValue">0</span>
    </label>

    <input type="range"
    min="-2"
    max="2"
    value="0"
    oninput="setImageControl('brightness',this.value)">

    <label>
        Contrast
        <span class="value" id="contrastValue">0</span>
    </label>

    <input type="range"
    min="-2"
    max="2"
    value="0"
    oninput="setImageControl('contrast',this.value)">

    <label>
        Kualitas JPEG
        <span class="value" id="qualityValue">25</span>
    </label>

    <input type="range"
    min="10"
    max="40"
    value="25"
    oninput="setQuality(this.value)">

    <button class="close-btn"
    onclick="toggleSettings()">
        Tutup Pengaturan
    </button>

</div>

<script>

// =====================================================
// KONEKSI STREAM KAMERA
// =====================================================

const camera = document.getElementById("camera");

function connectCamera() {

    camera.src =
        "http://" + location.hostname +
        ":81/stream?t=" + Date.now();

}

connectCamera();

camera.onload = function() {

    document.getElementById("status").innerText =
        "KAMERA TERHUBUNG";

};

camera.onerror = function() {

    document.getElementById("status").innerText =
        "MENGHUBUNGKAN ULANG...";

    setTimeout(connectCamera, 1500);

};

// =====================================================
// MENU
// =====================================================

function toggleMenu() {

    document.getElementById("menu")
    .classList.toggle("show");

    document.getElementById("settings")
    .classList.remove("show");

}

function toggleSettings() {

    document.getElementById("settings")
    .classList.toggle("show");

    document.getElementById("menu")
    .classList.remove("show");

}

// =====================================================
// FLASH
// =====================================================

function setFlash(state) {

    fetch("/flash?state=" + state);

}

// =====================================================
// RESOLUSI
// =====================================================

function setResolution() {

    let value =
    document.getElementById("resolution").value;

    fetch("/resolution?value=" + value);

}

// =====================================================
// ROTASI
// =====================================================

let rotation = 0;
let mirror = false;
let flip = false;

function updateTransform() {

    let scaleX = mirror ? -1 : 1;
    let scaleY = flip ? -1 : 1;

    camera.style.transform =
        "rotate(" + rotation + "deg) " +
        "scale(" + scaleX + "," + scaleY + ")";

    document.getElementById("rotationValue")
    .innerText = rotation + "°";

    document.getElementById("rotationSlider")
    .value = rotation;

}

function rotate(degree) {

    rotation = (rotation + degree + 360) % 360;

    updateTransform();

}

function setRotation(degree) {

    rotation = degree;

    updateTransform();

}

function sliderRotation() {

    rotation =
    parseInt(document.getElementById("rotationSlider").value);

    updateTransform();

}

function toggleMirror() {

    mirror = !mirror;

    document.getElementById("mirrorBtn")
    .innerText = mirror ? "Mirror ON" : "Mirror OFF";

    updateTransform();

}

function toggleFlip() {

    flip = !flip;

    document.getElementById("flipBtn")
    .innerText = flip ? "Flip ON" : "Flip OFF";

    updateTransform();

}

function resetView() {

    rotation = 0;
    mirror = false;
    flip = false;

    document.getElementById("mirrorBtn")
    .innerText = "Mirror OFF";

    document.getElementById("flipBtn")
    .innerText = "Flip OFF";

    updateTransform();

}

// =====================================================
// FULLSCREEN DAN LANDSCAPE
// =====================================================

async function fullscreenCamera() {

    let box = document.getElementById("cameraBox");

    try {

        if (box.requestFullscreen) {

            await box.requestFullscreen();

        } else if (box.webkitRequestFullscreen) {

            box.webkitRequestFullscreen();

        }

        if (
            screen.orientation &&
            screen.orientation.lock
        ) {

            await screen.orientation.lock("landscape");

        }

    } catch (error) {

        console.log(
            "Silakan putar HP secara manual ke landscape"
        );

    }

}

// =====================================================
// PENGATURAN BRIGHTNESS DAN CONTRAST
// =====================================================

function setImageControl(type, value) {

    fetch("/image?" + type + "=" + value);

    if (type === "brightness") {

        document.getElementById("brightnessValue")
        .innerText = value;

    }

    if (type === "contrast") {

        document.getElementById("contrastValue")
        .innerText = value;

    }

}

// =====================================================
// KUALITAS JPEG
// =====================================================

function setQuality(value) {

    document.getElementById("qualityValue")
    .innerText = value;

    fetch("/quality?value=" + value);

}

</script>

</body>
</html>

)rawliteral";

// =====================================================
// INISIALISASI KAMERA
// =====================================================

bool initCamera() {

    usePSRAM = psramFound();

    Serial.println();
    Serial.println("================================");
    Serial.println("PEMERIKSAAN MEMORI ESP32-CAM");
    Serial.println("================================");

    Serial.printf(
        "PSRAM terdeteksi: %s\n",
        usePSRAM ? "YA" : "TIDAK"
    );

    Serial.printf(
        "Total PSRAM: %u byte\n",
        (unsigned int)ESP.getPsramSize()
    );

    Serial.printf(
        "Sisa PSRAM: %u byte\n",
        (unsigned int)ESP.getFreePsram()
    );

    Serial.printf(
        "Sisa heap internal: %u byte\n",
        (unsigned int)ESP.getFreeHeap()
    );

    // -------------------------------------------------
    // KONFIGURASI PIN KAMERA
    // -------------------------------------------------

    camera_config_t config = {};

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;

    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;

    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;

    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;

    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    config.xclk_freq_hz = CAMERA_XCLK;

    config.pixel_format = PIXFORMAT_JPEG;

    // -------------------------------------------------
    // KONFIGURASI MEMORI KAMERA
    // -------------------------------------------------

    config.jpeg_quality = DEFAULT_QUALITY;

    // Satu frame buffer untuk menghemat memori.
    config.fb_count = 1;

    // Menggunakan mode yang membutuhkan sumber daya
    // lebih ringan dibandingkan mode latest multi-buffer.
    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

    if (usePSRAM) {

        Serial.println("Menggunakan PSRAM");

        config.frame_size = FRAMESIZE_QVGA;

        config.fb_location = CAMERA_FB_IN_PSRAM;

        currentFrameSize = FRAMESIZE_QVGA;

    } else {

        Serial.println("Menggunakan memori internal");

        config.frame_size = FRAMESIZE_QQVGA;

        config.fb_location = CAMERA_FB_IN_DRAM;

        currentFrameSize = FRAMESIZE_QQVGA;

        config.jpeg_quality = 30;

        currentQuality = 30;

    }

    // -------------------------------------------------
    // INISIALISASI KAMERA
    // -------------------------------------------------

    Serial.println();
    Serial.println("Memulai inisialisasi kamera...");

    esp_err_t err = esp_camera_init(&config);

    if (err != ESP_OK) {

        Serial.println();
        Serial.println("KAMERA GAGAL DIINISIALISASI");

        Serial.printf(
            "Kode error: 0x%x\n",
            err
        );

        Serial.printf(
            "Sisa heap internal: %u byte\n",
            (unsigned int)ESP.getFreeHeap()
        );

        Serial.printf(
            "Sisa PSRAM: %u byte\n",
            (unsigned int)ESP.getFreePsram()
        );

        return false;

    }

    // -------------------------------------------------
    // PENGATURAN SENSOR KAMERA
    // -------------------------------------------------

    sensor_t *sensor = esp_camera_sensor_get();

    if (sensor != NULL) {

        sensor->set_framesize(
            sensor,
            currentFrameSize
        );

        sensor->set_quality(
            sensor,
            currentQuality
        );

        sensor->set_brightness(
            sensor,
            0
        );

        sensor->set_contrast(
            sensor,
            0
        );

    }

    Serial.println();
    Serial.println("KAMERA BERHASIL DIINISIALISASI");

    Serial.printf(
        "Sisa heap setelah kamera aktif: %u byte\n",
        (unsigned int)ESP.getFreeHeap()
    );

    Serial.println(
        "Jumlah frame buffer: 1"
    );

    return true;

}

// =====================================================
// STREAM MJPEG
// =====================================================

static esp_err_t streamHandler(httpd_req_t *req) {

    camera_fb_t *fb = NULL;

    esp_err_t res = ESP_OK;

    char part_buf[80];

    static const char *STREAM_CONTENT_TYPE =
        "multipart/x-mixed-replace;boundary=frame";

    static const char *STREAM_BOUNDARY =
        "\r\n--frame\r\n";

    static const char *STREAM_PART =
        "Content-Type: image/jpeg\r\n"
        "Content-Length: %u\r\n\r\n";

    res = httpd_resp_set_type(
        req,
        STREAM_CONTENT_TYPE
    );

    if (res != ESP_OK) {

        return res;

    }

    httpd_resp_set_hdr(
        req,
        "Access-Control-Allow-Origin",
        "*"
    );

    httpd_resp_set_hdr(
        req,
        "Cache-Control",
        "no-cache, no-store, must-revalidate"
    );

    while (true) {

        fb = esp_camera_fb_get();

        if (fb == NULL) {

            Serial.println(
                "Gagal mengambil frame kamera"
            );

            res = ESP_FAIL;

            break;

        }

        if (fb->format != PIXFORMAT_JPEG) {

            esp_camera_fb_return(fb);

            res = ESP_FAIL;

            break;

        }

        // Kirim batas frame
        res = httpd_resp_send_chunk(
            req,
            STREAM_BOUNDARY,
            strlen(STREAM_BOUNDARY)
        );

        if (res != ESP_OK) {

            esp_camera_fb_return(fb);

            break;

        }

        // Header ukuran gambar
        size_t headerLength = snprintf(
            part_buf,
            sizeof(part_buf),
            STREAM_PART,
            (unsigned int)fb->len
        );

        res = httpd_resp_send_chunk(
            req,
            part_buf,
            headerLength
        );

        // Kirim data gambar
        if (res == ESP_OK) {

            res = httpd_resp_send_chunk(
                req,
                (const char *)fb->buf,
                fb->len
            );

        }

        // Kembalikan buffer ke driver
        esp_camera_fb_return(fb);

        if (res != ESP_OK) {

            break;

        }

        vTaskDelay(1);

    }

    return res;

}

// =====================================================
// SERVER STREAM
// =====================================================

void startStreamServer() {

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    config.server_port = STREAM_PORT;

    config.ctrl_port = 32769;

    config.max_uri_handlers = 4;

    config.stack_size = 8192;

    config.max_open_sockets = 2;

    config.lru_purge_enable = true;

    httpd_uri_t stream_uri = {

        .uri = "/stream",
        .method = HTTP_GET,
        .handler = streamHandler,
        .user_ctx = NULL

    };

    if (
        httpd_start(
            &stream_httpd,
            &config
        ) == ESP_OK
    ) {

        httpd_register_uri_handler(
            stream_httpd,
            &stream_uri
        );

        Serial.println(
            "Server stream berhasil diaktifkan"
        );

    } else {

        Serial.println(
            "Server stream gagal diaktifkan"
        );

    }

}

// =====================================================
// KONEKSI WIFI
// =====================================================

void connectWiFi() {

    Serial.println();
    Serial.println("================================");
    Serial.println("MENGHUBUNGKAN WIFI");
    Serial.println("================================");

    WiFi.setSleep(false);

    if (strlen(ROUTER_SSID) > 0) {

        WiFi.mode(WIFI_STA);

        WiFi.begin(
            ROUTER_SSID,
            ROUTER_PASS
        );

        Serial.println(
            "Menghubungkan ke router..."
        );

        unsigned long startTime = millis();

        while (
            WiFi.status() != WL_CONNECTED &&
            millis() - startTime < 15000
        ) {

            delay(500);

            Serial.print(".");

        }

    }

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println();

        Serial.println(
            "WiFi router berhasil terhubung"
        );

        Serial.print("IP ESP32-CAM: ");

        Serial.println(
            WiFi.localIP()
        );

    } else {

        Serial.println();

        Serial.println(
            "Router tidak terhubung"
        );

        Serial.println(
            "Mengaktifkan hotspot ESP32-CAM"
        );

        WiFi.mode(WIFI_AP);

        bool apStatus = WiFi.softAP(
            AP_SSID,
            AP_PASS,
            1,
            false,
            4
        );

        if (apStatus) {

            Serial.println(
                "Hotspot berhasil diaktifkan"
            );

            Serial.print("SSID: ");

            Serial.println(AP_SSID);

            Serial.print("IP Hotspot: ");

            Serial.println(
                WiFi.softAPIP()
            );

        } else {

            Serial.println(
                "Hotspot gagal diaktifkan"
            );

        }

    }

    // Daya pancar Wi-Fi sekitar 19,5 dBm.
    esp_wifi_set_max_tx_power(78);

}

// =====================================================
// HALAMAN UTAMA
// =====================================================

void handleRoot() {

    server.send_P(
        200,
        "text/html",
        INDEX_HTML
    );

}

// =====================================================
// FLASH LED
// =====================================================

void handleFlash() {

    if (server.hasArg("state")) {

        int state = server.arg("state").toInt();

        flashState = (state == 1);

        digitalWrite(
            FLASH_GPIO_NUM,
            flashState ? HIGH : LOW
        );

    }

    server.send(
        200,
        "text/plain",
        flashState ? "ON" : "OFF"
    );

}

// =====================================================
// PENGATURAN RESOLUSI
// =====================================================

void handleResolution() {

    if (!server.hasArg("value")) {

        server.send(
            400,
            "text/plain",
            "Parameter tidak tersedia"
        );

        return;

    }

    int value = server.arg("value").toInt();

    framesize_t selectedSize;

    switch (value) {

        case 5:
            selectedSize = FRAMESIZE_QVGA;
            break;

        case 8:
            selectedSize = FRAMESIZE_VGA;
            break;

        case 9:
            selectedSize = FRAMESIZE_SVGA;
            break;

        case 10:
            selectedSize = FRAMESIZE_XGA;
            break;

        case 11:
            selectedSize = FRAMESIZE_HD;
            break;

        case 12:
            selectedSize = FRAMESIZE_SXGA;
            break;

        case 13:
            selectedSize = FRAMESIZE_UXGA;
            break;

        default:
            selectedSize = FRAMESIZE_QVGA;
            break;

    }

    // Tanpa PSRAM, batasi resolusi agar memori internal
    // tidak terbebani terlalu besar.
    if (!usePSRAM && value != 5) {

        server.send(
            400,
            "text/plain",
            "Resolusi tinggi memerlukan PSRAM"
        );

        return;

    }

    sensor_t *sensor = esp_camera_sensor_get();

    if (sensor == NULL) {

        server.send(
            500,
            "text/plain",
            "Sensor tidak tersedia"
        );

        return;

    }

    int result = sensor->set_framesize(
        sensor,
        selectedSize
    );

    if (result == 0) {

        currentFrameSize = selectedSize;

        server.send(
            200,
            "text/plain",
            "Resolusi berhasil diubah"
        );

    } else {

        server.send(
            500,
            "text/plain",
            "Gagal mengubah resolusi"
        );

    }

}

// =====================================================
// BRIGHTNESS DAN CONTRAST
// =====================================================

void handleImageControl() {

    sensor_t *sensor = esp_camera_sensor_get();

    if (sensor == NULL) {

        server.send(
            500,
            "text/plain",
            "Sensor tidak tersedia"
        );

        return;

    }

    if (server.hasArg("brightness")) {

        currentBrightness = constrain(
            server.arg("brightness").toInt(),
            -2,
            2
        );

        sensor->set_brightness(
            sensor,
            currentBrightness
        );

    }

    if (server.hasArg("contrast")) {

        currentContrast = constrain(
            server.arg("contrast").toInt(),
            -2,
            2
        );

        sensor->set_contrast(
            sensor,
            currentContrast
        );

    }

    server.send(
        200,
        "text/plain",
        "OK"
    );

}

// =====================================================
// KUALITAS JPEG
// =====================================================

void handleQuality() {

    if (!server.hasArg("value")) {

        server.send(
            400,
            "text/plain",
            "Parameter tidak tersedia"
        );

        return;

    }

    currentQuality = constrain(
        server.arg("value").toInt(),
        10,
        40
    );

    sensor_t *sensor = esp_camera_sensor_get();

    if (sensor != NULL) {

        sensor->set_quality(
            sensor,
            currentQuality
        );

    }

    server.send(
        200,
        "text/plain",
        "OK"
    );

}

// =====================================================
// ROUTE WEB SERVER
// =====================================================

void setupRoutes() {

    server.on(
        "/",
        HTTP_GET,
        handleRoot
    );

    server.on(
        "/flash",
        HTTP_GET,
        handleFlash
    );

    server.on(
        "/resolution",
        HTTP_GET,
        handleResolution
    );

    server.on(
        "/image",
        HTTP_GET,
        handleImageControl
    );

    server.on(
        "/quality",
        HTTP_GET,
        handleQuality
    );

    server.begin();

    Serial.println(
        "Web server berhasil diaktifkan"
    );

}

// =====================================================
// SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();

    Serial.println(
        "================================"
    );

    Serial.println(
        "ESP32-CAM LIVE MONITOR"
    );

    Serial.println(
        "================================"
    );

    // -------------------------------------------------
    // FLASH
    // -------------------------------------------------

    pinMode(
        FLASH_GPIO_NUM,
        OUTPUT
    );

    digitalWrite(
        FLASH_GPIO_NUM,
        LOW
    );

    // -------------------------------------------------
    // INISIALISASI KAMERA TERLEBIH DAHULU
    // -------------------------------------------------

    // Kamera diinisialisasi sebelum Wi-Fi agar
    // alokasi memori kamera tidak bersaing dengan
    // alokasi memori Wi-Fi saat startup.

    cameraReady = initCamera();

    if (!cameraReady) {

        Serial.println();

        Serial.println(
            "SISTEM BERHENTI: KAMERA GAGAL"
        );

        Serial.println(
            "Periksa PSRAM dan koneksi kamera."
        );

        return;

    }

    // -------------------------------------------------
    // KONEKSI WIFI SETELAH KAMERA AKTIF
    // -------------------------------------------------

    connectWiFi();

    // -------------------------------------------------
    // WEB SERVER
    // -------------------------------------------------

    setupRoutes();

    // -------------------------------------------------
    // STREAM SERVER
    // -------------------------------------------------

    startStreamServer();

    // -------------------------------------------------
    // INFORMASI AKHIR
    // -------------------------------------------------

    Serial.println();

    Serial.println(
        "================================"
    );

    Serial.println(
        "SISTEM ESP32-CAM SIAP"
    );

    Serial.println(
        "================================"
    );

    if (WiFi.status() == WL_CONNECTED) {

        Serial.print(
            "Dashboard: http://"
        );

        Serial.println(
            WiFi.localIP()
        );

    } else {

        Serial.println(
            "Dashboard: http://192.168.4.1"
        );

    }

    Serial.println(
        "Stream: port 81"
    );

    Serial.println(
        "Mode kamera: MJPEG"
    );

    Serial.println(
        "Frame buffer: 1"
    );

}

// =====================================================
// LOOP
// =====================================================

unsigned long lastWiFiCheck = 0;

void loop() {

    if (!cameraReady) {

        delay(1000);

        return;

    }

    server.handleClient();

    // Pemeriksaan koneksi Wi-Fi
    if (
        WiFi.getMode() == WIFI_STA &&
        WiFi.status() != WL_CONNECTED &&
        millis() - lastWiFiCheck >= 10000
    ) {

        lastWiFiCheck = millis();

        Serial.println(
            "Wi-Fi terputus, mencoba menyambungkan kembali..."
        );

        WiFi.reconnect();

    }

    delay(1);

}
