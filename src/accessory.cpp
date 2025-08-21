#include "accessory.h"
#include "ui.h"
#include <stdio.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

//======================== RTC =================================
#include <ESP32Time.h>  //user ESP32 Internal Realtime Clock
ESP32Time rtc;          //offset GMT+7
//mytime currentTime;

String TZoffset = "0";
#define UTC_OFFSET_DST 0
#define NTP_SERVER "pool.ntp.org"

void initRTC() {

  // Convert GMT string to int and validate
  int gmtOffset = TZoffset.toInt();
  if (gmtOffset < -12 || gmtOffset > 14) {
    Serial.println(F("Invalid GMT offset, defaulting to 0"));
    gmtOffset = 0;
  }

  int32_t UTC_OFFSET = 3600 * TZoffset.toInt();
  configTime(UTC_OFFSET, UTC_OFFSET_DST, NTP_SERVER);
  delay(100);
  //---------set with NTP---------------
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    rtc.setTimeStruct(timeinfo);
    Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
  } else {
    Serial.print(F("Unable to setup RTC!\n"));
  }
}

//get current time
String get_current_time() {

  struct tm timeinfo = rtc.getTimeStruct();  //get time from esp32 RTC
#ifdef SERIAL_DEBUG
  Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");  //  (tm struct) Sunday, January 17 2021 07:24:38
#endif
  /*
  //Serial.println(&timeinfo, "%H:%M:%S - %d/%m/%Y   %Z");
  currentTime.h = timeinfo.tm_hour;
  currentTime.m = timeinfo.tm_min;
  currentTime.s = timeinfo.tm_sec; */
  char buffer[16];  // Enough for "HH:MM:SS\0"
  strftime(buffer, sizeof(buffer), "%H:%M:%S", &timeinfo);
  return String(buffer);
}


/*------------ SOUND EFFECT ----------*/
#define speakerChannel 2
#define SPEAKER_PIN 26  //speaker

void initSpeaker() {
  pinMode(SPEAKER_PIN, OUTPUT);                //speaker
  ledcSetup(speakerChannel, 1500, 10);         //speaker 10 bit
  ledcAttachPin(SPEAKER_PIN, speakerChannel);  //attach speaker
}

void beepbeep() {  //2 shot beep
  initSpeaker();
  ledcWriteTone(speakerChannel, 2000);
  delay(50);
  ledcWriteTone(speakerChannel, 0);
  delay(50);
  ledcWriteTone(speakerChannel, 2000);
  delay(50);
  ledcWriteTone(speakerChannel, 0);
}
void beep() {
  initSpeaker();
  ledcWriteTone(speakerChannel, 2000);
  delay(500);
  ledcWriteTone(speakerChannel, 0);
}
void clickSound() {
  initSpeaker();
  ledcWriteTone(speakerChannel, 5000);
  delay(5);
  ledcWriteTone(speakerChannel, 0);
}

//-----------  auto dim backlight function ------------
#define backlightChannel 0

void autoDim() {
  // LDR removed on this hardware; auto-dimming disabled.
}

void init_TFT_BL(uint8_t BL_PIN) {
  // Guard: skip if pin number is invalid for this chip
  if (!digitalPinIsValid(BL_PIN)) {
    Serial.println(F("[BL] Skipping backlight init: invalid pin"));
    return;
  }
  pinMode(BL_PIN, OUTPUT);
  ledcSetup(backlightChannel, 12000, 8);
  ledcAttachPin(BL_PIN, backlightChannel);
  ledcWrite(backlightChannel, 127);  // set screen brightness
}

//------------ Check new firmware update from web flasher --------------------
/*manifest.json
{
    "name": "PrintpooP",
    "version": "1.3.2",
    "new_install_prompt_erase": true, 
    "new_install_improv_wait_time": 0,
    "builds": [
      {
        "chipFamily": "ESP32",
        "parts": [
          { "path": "bootloader.bin", "offset": 4096 },
          { "path": "partitions.bin", "offset": 32768},
          { "path": "boot_app0.bin", "offset": 57344 },
          { "path": "printpoop24_app.ino.bin", "offset": 65536 }
        ]
      }
    ]
}*/

String current_version = "";    // current firmware version
bool firmware_checked = false;  //check firmware flag
String firmware_manifest = "";
//------------------------------------------------
void setVersion(const String ver, String manifest) {
  current_version = ver;
  firmware_manifest = manifest;
}

//function return firmware version to integer number
int versionToNumber(String version) {
  int major = version.substring(0, version.indexOf('.')).toInt();
  version = version.substring(version.indexOf('.') + 1);
  int minor = version.substring(0, version.indexOf('.')).toInt();
  version = version.substring(version.indexOf('.') + 1);
  int patch = version.toInt();
  // Combine the parts into a single integer for comparison
  return major * 10000 + minor * 100 + patch;
}
//----------------------------------------
//check a new firmware version available on github
bool newFirmwareAvailable() {
  Serial.print(F("\nChecking firmware updates\nCurrent version: "));
  Serial.println(current_version);
  // fetch the latest version from manifest.json
  String latestURL = String("https://vaandcob.github.io/webpage/firmware/printpoop/") + firmware_manifest;
  HTTPClient http;
  String payload = "";

  // Serial.print(F("Fetching manifest from: "));
  // Serial.println(latestURL);

  http.begin(latestURL);              // Specify the target server
  int httpResponseCode = http.GET();  // Send the GET request

  if (httpResponseCode > 0) {  // Check if the request was successful
    // Handle potential redirection
    if (httpResponseCode == HTTP_CODE_MOVED_PERMANENTLY || httpResponseCode == HTTP_CODE_FOUND) {
      String newUrl = http.header("Location");
      http.end();                     // End the current connection before starting a new one
      http.begin(newUrl);             // Begin new request with the new URL
      httpResponseCode = http.GET();  // Send the GET request to the new URL

      if (httpResponseCode > 0) {
        payload = http.getString();  // Get payload from redirected URL
      } else {
        http.end();
        return false;  // Failed after redirect
      }
    } else {
      payload = http.getString();  // Get payload from original URL
    }

    // --- ArduinoJson Parsing ---
    if (!payload.isEmpty()) {
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, payload);
      if (error) {
        Serial.print(F("deserializeJson() failed: "));
        Serial.println(error.c_str());
        http.end();
        return false;
      }

      // Check if the "version" key exists
      if (!doc["version"].isNull()) {
        const char* latestVersion_cstr = doc["version"];    // Get as const char*
        String latestVersion = String(latestVersion_cstr);  // Convert to Arduino String
        Serial.printf("Latest firmware: %s\n", latestVersion);
        firmware_checked = true;

        // version comparision
        if (versionToNumber(latestVersion) > versionToNumber(current_version)) {
          Serial.println(F("-> New firmware version available"));
          http.end();
          return true;
        } else {
          Serial.println(F("-> Firmware is up to date"));
          http.end();
          return false;
        }
      } else {
        Serial.println(F("Manifest JSON does not contain 'version' key."));
        http.end();
        return false;
      }
    } else {
      Serial.println(F("Received empty payload."));
      http.end();
      return false;
    }
    // --- End ArduinoJson Parsing ---
  } else {  // Initial HTTP Request failed
    Serial.print(F("Initial HTTP Request failed. Error code: "));
    Serial.println(httpResponseCode);
  }
  http.end();    // Close connection
  return false;  // Default return if something went wrong or no new version
}

//======================== MPU6050 =================================
bool print_started = false;
bool print_swing_now = false;
static long print_timer = 0;
static const int maxAngle = 350;
bool mpu_install = false; // IMU present flag (QMI8658)
#include <Wire.h>
#include <QMI8658.h>

void mpu_init(byte sda, byte scl) {
  Wire.begin(sda, scl);
  Wire.setClock(400000);
  delay(50);
  // Try a probe read; QMI8658_read_xyz fills accel (m/s^2 or mg) and gyro arrays
  float a[3] = {0}, g[3] = {0};
  QMI8658_read_xyz(a, g, nullptr);
  // Heuristic: if all zeros, assume not present
  if (a[0] == 0.0f && a[1] == 0.0f && a[2] == 0.0f) {
    Serial.println("❌ QMI8658 not detected");
    mpu_install = false;
  } else {
    Serial.println("✅ QMI8658 detected");
    mpu_install = true;
  }
}

int16_t mpu_read() {
  float a[3] = {0}, g[3] = {0};
  QMI8658_read_xyz(a, g, nullptr);
  // Use Y-axis acceleration; map roughly to lv_img_set_angle units (-360..3600 in 0.1 degree)
  // a[1] may be in m/s^2 or mg depending on library; scale conservatively for animation
  float ay = a[1];
  int16_t angle = (int16_t)(-ay * 10); // negative to match previous direction
  if (angle > maxAngle) angle = maxAngle;
  if (angle < -maxAngle) angle = -maxAngle;
  return angle;
}

static int detectRotationFromIMU(int samples = 8, float thresh = 300.0f) {
  float ax = 0, ay = 0, az = 0;
  float a[3], g[3];
  for (int i = 0; i < samples; ++i) {
      QMI8658_read_xyz(a, g, nullptr);
      ax += a[0];
      ay += a[1];
      az += a[2];
      delay(10);
  }
  ax /= samples;
  ay /= samples;

  if (fabs(ax) > fabs(ay)) {
      if (ax >  thresh) return 2;   // USB at left
      if (ax < -thresh) return 0;   // USB at right
  } else {
      if (ay >  thresh) return 3;   // USB at bottom
      if (ay < -thresh) return 1;   // USB at top
  }
  return -1;
}
//printpoop swing animation while printing
void print_animation() {
  if (mpu_install) {
    if (strcmp(lv_label_get_text(ui_status_label_printstage), "Printing") == 0) {
      if (!print_started) {
        print_started = true;
        print_timer = millis();  //reset timer
      } else {
        if (!print_swing_now && (millis() - print_timer > 60000)) {  //time out show swing animation
          print_swing_now = true;
          Serial.println("print swing");
          lv_label_set_text(ui_status_label_ppmessage, "Touch the screen to stop swinging");
          lv_obj_add_flag(ui_status_image_ppimage, LV_OBJ_FLAG_HIDDEN);
          lv_obj_clear_flag(ui_status_image_swing, LV_OBJ_FLAG_HIDDEN);
        }
      }
    } else {  // switch back to normal animation
      if (print_swing_now) {
        print_started = false;
        print_swing_now = false;
        lv_obj_add_flag(ui_status_image_swing, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_status_image_ppimage, LV_OBJ_FLAG_HIDDEN);
        lv_anim_del(ui_status_image_swing, NULL);
        lv_label_set_text(ui_status_label_ppmessage, "Meow! I am PrintpooP (Swipe left/right for pages)");
      }
    }

    if (print_swing_now) {  //animate swing animation
      lv_img_set_angle(ui_status_image_swing, mpu_read());
    }
  }
}