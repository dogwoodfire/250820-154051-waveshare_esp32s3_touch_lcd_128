/**
 * @file printpoop_app.ino
 * @author Va&Cob
 * @date 2025-05-01
 * @copyright Copyright (c) 2025 Va&Cob
 *
 * Hardware: CYD 2.4" ESP32 Dev Board
 * IDE: Arduino IDE 2.3.6
 * ESP32 Core: 2.0.7
 * Partition scheme: Max App Only (3.9MB)
**/

#include <Arduino.h>
// Optional local overrides (pins, backlight, etc.)
#if __has_include("config.local.h")
  #include "config.local.h"
#elif __has_include("config.sample.h")
  #include "config.sample.h"
#endif


// Provide a version string for this build (needed by setVersion/Serial prints)
#ifndef VERSION_STRING
#define VERSION_STRING "1.4.6 (Waveshare-S3 port)"
#endif
// Match mqtt.h: `extern const String version;`
const String version = VERSION_STRING;

const char* compile_date = __DATE__ " " __TIME__;

//-------------------------------------------------------
// --- TFT_eSPI config for Waveshare ESP32-S3 1.28" Round (GC9A01)
#ifndef USER_SETUP_LOADED
  #define USER_SETUP_LOADED 1
#endif
#ifndef GC9A01_DRIVER
  #define GC9A01_DRIVER 1
#endif
#ifndef TFT_WIDTH
  #define TFT_WIDTH 240
#endif
#ifndef TFT_HEIGHT
  #define TFT_HEIGHT 240
#endif
#ifndef TFT_MOSI
  #define TFT_MOSI 11
#endif
#ifndef TFT_SCLK
  #define TFT_SCLK 12
#endif
#ifndef TFT_CS
  #define TFT_CS   10
#endif
#ifndef TFT_DC
  #define TFT_DC   13
#endif
#ifndef TFT_RST
  #define TFT_RST  14
#endif
#ifndef TFT_BL
  #define TFT_BL   21
#endif
#ifndef SPI_FREQUENCY
  #define SPI_FREQUENCY       40000000
#endif
#ifndef SPI_READ_FREQUENCY
  #define SPI_READ_FREQUENCY  20000000
#endif

#include <TFT_eSPI.h>
#ifndef LV_CONF_INCLUDE_SIMPLE
#define LV_CONF_INCLUDE_SIMPLE 1
#endif  // Tell LVGL to look for custom lv_conf.
#include "lv_conf.h"              // Include your custom configuration FIRST before lvgl.h
#include "lvgl.h"
#include <TFT_eSPI.h>
#include "ui.h"

#include <Wire.h>
#include "CST816S.h"   // Touch controller used on Waveshare 1.28" round LCD

//Pin configuration
#define SELECTOR_PIN 0
#define LED_RED 4
#define LED_GREEN 16
#define LED_BLUE 17

#ifndef TFT_ROTATION
#define TFT_ROTATION 0
#endif
#ifndef TFT_BL
#define TFT_BL 2  // fallback; override in config.local.h to match your board
#endif
// I2C pins (override in config.local.h if needed). If not defined, use typical ESP32-S3 defaults
#ifndef I2C_SDA_PIN
#define I2C_SDA_PIN 8
#endif
#ifndef I2C_SCL_PIN
#define I2C_SCL_PIN 9
#endif

// SOUNDER and RTC
#include "accessory.h"
#include "mqtt.h"
#include "nes_audio.h"

TFT_eSPI tft; // TFT_eSPI instance; resolution configured by setup header (GC9A01 240x240)

static CST816S touch(8, 9, -1, 3);

// --- Touch / input control state (ported from MouseEars style) ---
#ifndef NIGHT_WAKE_WINDOW_MS
#define NIGHT_WAKE_WINDOW_MS 30000UL
#endif
static uint32_t s_inputFreezeUntil = 0;
static bool     s_nightHours       = false;
static bool     s_displaySleeping  = false;
static uint32_t s_nightWakeUntil   = 0;
static uint32_t g_lastUserInteraction = 0;
static int      detectedRotation   = 0; // 0..3

// Minimal wake hook (replace with your real implementation if available)
static inline void displayWake() { s_displaySleeping = false; }

/* Display flushing */
void my_disp_flush(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t *color_p) {
  uint32_t w = (area->x2 - area->x1 + 1);
  uint32_t h = (area->y2 - area->y1 + 1);
  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushColors((uint16_t *)&color_p->full, w * h, true);
  tft.endWrite();
  lv_disp_flush_ready(disp_drv);
}
/* Touch pad callback */
void my_touchpad_read(lv_indev_drv_t *indev_driver, lv_indev_data_t *data) {
    // Respect global input freeze window
    if (millis() < s_inputFreezeUntil) {
        data->state = LV_INDEV_STATE_REL;
        return;
    }

    bool touched = touch.available();

    // Night mode: if in night hours and display is sleeping, a touch wakes it for 30s
    if (touched && s_nightHours && s_displaySleeping) {
        displayWake();
        s_nightWakeUntil = millis() + NIGHT_WAKE_WINDOW_MS;
        data->state = LV_INDEV_STATE_REL; // swallow the waking touch
        return;
    }

    data->state = touched ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;

    if (touched) {
        g_lastUserInteraction = millis();
        uint16_t raw_x = 0, raw_y = 0;
        raw_x = touch.data.x;
        raw_y = touch.data.y;

        switch (detectedRotation) {
            case 0: data->point.x = raw_x;                  data->point.y = raw_y;                   break;
            case 1: data->point.x = raw_y;                  data->point.y = TFT_HEIGHT - raw_x;      break;
            case 2: data->point.x = TFT_WIDTH - raw_x;      data->point.y = TFT_HEIGHT - raw_y;      break;
            case 3: data->point.x = TFT_HEIGHT - raw_y;     data->point.y = raw_x;                   break;
            default: data->point.x = raw_x;                 data->point.y = raw_y;                   break;
        }
    }
}

//------------------------------------------------------
void setup() {
  //init communication
  Serial.begin(115200);
  delay(500);
  Serial.print(F("\n<< PrintpooP >> by Va&Cob\nVersion "));
  Serial.print(version);
  Serial.print(F(" | "));
  Serial.println(compile_date);

  setVersion(version.c_str(), "printpoop_waveshare_s3.json");

  //pin configuration
  pinMode(SELECTOR_PIN, INPUT_PULLUP);  //button
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);
  digitalWrite(LED_RED, HIGH);
  digitalWrite(LED_GREEN, HIGH);
  digitalWrite(LED_BLUE, HIGH);

  mpu_init(I2C_SDA_PIN, I2C_SCL_PIN); // I2C bus shared with touch if applicable

  //init TFT
  Serial.println("Init TFT...");
  tft.begin();
  Serial.println("TFT OK");
  tft.setRotation(TFT_ROTATION);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  touch.begin();

  // LVGL display buffers
  static lv_color_t buf1[TFT_WIDTH * 40];  // Buffer for 40 rows (~19.2 KB)
  static lv_color_t buf2[TFT_WIDTH * 40];  // Optional second buffer for double-buffering
  static lv_disp_draw_buf_t draw_buf;
  lv_init();
  lv_disp_draw_buf_init(&draw_buf, buf1, buf2, TFT_WIDTH * 40);  // 40 rows buffered

  // Register display driver
  static lv_disp_drv_t disp_drv;
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = TFT_WIDTH;
  disp_drv.ver_res = TFT_HEIGHT;
  disp_drv.flush_cb = my_disp_flush;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  // Touch input driver
  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = my_touchpad_read;
  lv_indev_drv_register(&indev_drv);

  ui_init();

 // lv_label_set_text(ui_status_label_printstage,"Idle"); //test swing
}

//------------------------------------------------------
void loop() {

  lv_timer_handler();
  autoDim();
  wm.process();
  wifi_status();
  mqtt_handler();
  update_clock();
  idle_animation();
  print_animation();
}
//------------------------------------------------------