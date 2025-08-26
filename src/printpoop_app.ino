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

// Forward-declare page switch handlers from ui_events.cpp
void switch_previous_page(lv_event_t* e);
void switch_next_page(lv_event_t* e);

#include <Wire.h>
#include "CST816S.h"   // Touch controller used on Waveshare 1.28" round LCD
#include <QMI8658.h>
extern bool mpu_install;  // defined in accessory.cpp
extern uint8_t g_qmi_addr; // from accessory.cpp



#ifndef IMU_DEBUG_OVERLAY
#define IMU_DEBUG_OVERLAY 0   // show IMU orientation instead of touch coords
#endif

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
// I2C pins (override in config.local.h if needed). If not defined, use Waveshare ESP32-S3 1.28" official I2C1 pins
#ifndef I2C_SDA_PIN
#define I2C_SDA_PIN 6   // Waveshare ESP32-S3 1.28" -> I2C1_SDA = GPIO6
#endif
#ifndef I2C_SCL_PIN
#define I2C_SCL_PIN 7   // Waveshare ESP32-S3 1.28" -> I2C1_SCL = GPIO7
#endif

#ifndef TOUCH_SDA_PIN
#define TOUCH_SDA_PIN I2C_SDA_PIN
#endif
#ifndef TOUCH_SCL_PIN
#define TOUCH_SCL_PIN I2C_SCL_PIN
#endif
#ifndef TOUCH_RST_PIN
#define TOUCH_RST_PIN 13  // TP_RST
#endif
#ifndef TOUCH_IRQ_PIN
#define TOUCH_IRQ_PIN 5   // TP_INT (active-low)
#endif

#ifndef TOUCH_IRQ_ACTIVE_LEVEL
#define TOUCH_IRQ_ACTIVE_LEVEL LOW  // CST816S IRQ is active-low on Waveshare boards
#endif

// --- Touch debug ------------------------------------------------------------
#ifndef TOUCH_DEBUG
#define TOUCH_DEBUG 0  // set to 0 to disable verbose touch debug
#endif

#ifndef TOUCH_FORCE_NAV_TEST
#define TOUCH_FORCE_NAV_TEST 0   // set to 1 to force navigation on first touch (diagnostic)
#endif

#ifndef TOUCH_COORD_OVERLAY
#define TOUCH_COORD_OVERLAY 0   // disabled; IMU overlay will be used instead
#endif

#if IMU_DEBUG_OVERLAY
static lv_obj_t* s_imuLabel = nullptr;
static uint32_t  s_lastImuUpdate = 0;
static void imu_debug_overlay_tick();
#endif

#if TOUCH_COORD_OVERLAY
static lv_obj_t* s_touchLabel = nullptr;
#endif

// Track observed raw ranges for quick sanity
static uint16_t s_raw_min_x = 0x0FFF, s_raw_min_y = 0x0FFF;
static uint16_t s_raw_max_x = 0,      s_raw_max_y = 0;

// LVGL event debug helper
static const char* code_name(lv_event_code_t code) {
  switch (code) {
    case LV_EVENT_PRESSED: return "PRESSED";
    case LV_EVENT_PRESSING: return "PRESSING";
    case LV_EVENT_PRESS_LOST: return "PRESS_LOST";
    case LV_EVENT_SHORT_CLICKED: return "SHORT_CLICKED";
    case LV_EVENT_LONG_PRESSED: return "LONG_PRESSED";
    case LV_EVENT_CLICKED: return "CLICKED";
    case LV_EVENT_RELEASED: return "RELEASED";
    case LV_EVENT_GESTURE: return "GESTURE";
    case LV_EVENT_FOCUSED: return "FOCUSED";
    case LV_EVENT_DEFOCUSED: return "DEFOCUSED";
    default: return "OTHER";
  }
}

// Print object flags in a compact way
static void print_flags(lv_obj_t* o) {
  Serial.print(" flags=");
  Serial.print(lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE) ? 'C' : '-');
  Serial.print(lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) ? 'S' : '-');
  Serial.print(lv_obj_has_flag(o, LV_OBJ_FLAG_GESTURE_BUBBLE) ? 'G' : '-');
  Serial.print(lv_obj_has_flag(o, LV_OBJ_FLAG_ADV_HITTEST) ? 'A' : '-');
}

static void dump_obj(lv_obj_t* o, int depth) {
  if (!o) return;
  for (int i=0;i<depth;i++) Serial.print("  ");
  lv_coord_t x = lv_obj_get_x(o), y = lv_obj_get_y(o);
  lv_coord_t w = lv_obj_get_width(o), h = lv_obj_get_height(o);
  Serial.print((uintptr_t)o, HEX);
  Serial.print(" pos="); Serial.print(x); Serial.print(","); Serial.print(y);
  Serial.print(" size="); Serial.print(w); Serial.print("x"); Serial.print(h);
  print_flags(o);
  Serial.println();
  uint32_t cnt = lv_obj_get_child_cnt(o);
  for (uint32_t i=0;i<cnt;i++) dump_obj(lv_obj_get_child(o, i), depth+1);
}

static void debug_dump_screen_tree(const char* tag, lv_obj_t* root) {
  Serial.print("[TREE] "); Serial.println(tag);
  dump_obj(root ? root : lv_scr_act(), 0);
}

// ---- Setup Tab helpers (discover page container and header) ----
static lv_obj_t* g_setup_pages = nullptr;  // horizontally scrollable pages (width 240, height ~190)
static lv_obj_t* g_setup_header = nullptr; // header area (height ~50)
static int       g_setup_tab_count = 0;

static lv_obj_t* find_obj_by_size(lv_obj_t* root, lv_coord_t w, lv_coord_t h, int tol_w, int tol_h) {
  if (!root) return nullptr;
  lv_coord_t rw = lv_obj_get_width(root);
  lv_coord_t rh = lv_obj_get_height(root);
  if (abs(rw - w) <= tol_w && abs(rh - h) <= tol_h) return root;
  uint32_t cnt = lv_obj_get_child_cnt(root);
  for (uint32_t i=0;i<cnt;i++) {
    lv_obj_t* c = find_obj_by_size(lv_obj_get_child(root,i), w, h, tol_w, tol_h);
    if (c) return c;
  }
  return nullptr;
}

static lv_obj_t* find_pages_container(lv_obj_t* root) {
  // Heuristic: size ~240x190, scrollable
  lv_obj_t* cand = find_obj_by_size(root, 240, 190, 8, 16);
  if (!cand) return nullptr;
  if (!lv_obj_has_flag(cand, LV_OBJ_FLAG_SCROLLABLE)) return nullptr;
  return cand;
}

static void set_setup_tab(int idx) {
  if (!g_setup_pages) return;
  int cnt = (int)lv_obj_get_child_cnt(g_setup_pages);
  if (cnt <= 0) return;
  if (idx < 0) idx = 0;
  if (idx >= cnt) idx = cnt - 1;
  lv_coord_t w = lv_obj_get_width(g_setup_pages);
  lv_coord_t target_x = idx * w;
  Serial.print("[TAB] set_setup_tab -> "); Serial.print(idx);
  Serial.print(" (scroll x="); Serial.print(target_x); Serial.println(")");
  lv_obj_scroll_to_x(g_setup_pages, target_x, LV_ANIM_ON);
}

static void setup_header_click_cb(lv_event_t* e) {
  if (!g_setup_header || !g_setup_pages) return;
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  // Use screen x to choose tab bucket
  lv_indev_t* indev = lv_indev_get_act();
  if (!indev) return;
  lv_point_t p; lv_indev_get_point(indev, &p);
  int cnt = (int)lv_obj_get_child_cnt(g_setup_pages);
  if (cnt <= 0) return;
  int idx = (int)((long)p.x * cnt / TFT_WIDTH);  // split header into equal widths
  if (idx < 0) idx = 0; if (idx >= cnt) idx = cnt - 1;
  // Serial.print("[TAB] header click -> idx="); Serial.println(idx);
  set_setup_tab(idx);
}

static void setup_pages_gesture_cb(lv_event_t* e) {
  if (!g_setup_pages) return;
  if (lv_event_get_code(e) != LV_EVENT_GESTURE) return;
  lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
  int cnt = (int)lv_obj_get_child_cnt(g_setup_pages);
  if (cnt <= 0) return;
  // Approximate current index from scroll x
  lv_coord_t scroll_x = lv_obj_get_scroll_x(g_setup_pages);
  lv_coord_t w = lv_obj_get_width(g_setup_pages);
  int cur = (w > 0) ? (int)((scroll_x + w/2)/w) : 0;
  if (dir == LV_DIR_LEFT)  cur++;
  if (dir == LV_DIR_RIGHT) cur--;
  // Serial.print("[TAB] gesture dir="); Serial.print((int)dir);
  // Serial.print(" -> new idx="); Serial.println(cur);
  set_setup_tab(cur);
}

// Make debug overlay objects completely pass-through to touch hit-testing
static void passthrough_hit_test_cb(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_HIT_TEST) {
    lv_hit_test_info_t* info = (lv_hit_test_info_t*)lv_event_get_param(e);
    info->res = false; // never considered "hit" (LVGL v8.x uses 'res')
  }
}
static void lv_debug_event_cb(lv_event_t* e) {
  lv_event_code_t code = lv_event_get_code(e);
  // Only log interesting input events, avoid render/size spam
  #if TOUCH_DEBUG
    switch (code) {
      case LV_EVENT_PRESSED:
      case LV_EVENT_PRESSING:
      case LV_EVENT_PRESS_LOST:
      case LV_EVENT_SHORT_CLICKED:
      case LV_EVENT_LONG_PRESSED:
      case LV_EVENT_CLICKED:
      case LV_EVENT_RELEASED:
      case LV_EVENT_GESTURE: {
        lv_obj_t* target = lv_event_get_target(e);
        Serial.print("[LVGL] "); Serial.print(code_name(code));
        Serial.print(" target="); Serial.println((uintptr_t)target, HEX);
        break;
      }
      default: break;
    }
    #else
      (void)e; // diagnostics disabled
  #endif
}

// Fallback: allow tapping anywhere on the Setup screen to try to switch tabs if TabView is not hit
static void setup_screen_click_fallback_cb(lv_event_t* e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
  // Try to find a TabView among children and switch to next tab
  lv_obj_t* root = (lv_obj_t*)lv_event_get_user_data(e);
  if (!root) root = lv_event_get_target(e);
  // Depth-first search for a TabView (heuristic: widget sized like the screen and scrollable)
  lv_obj_t* candidate = nullptr;
  lv_obj_t* stack[16]; int sp=0; stack[sp++] = root;
  while (sp>0) {
    lv_obj_t* o = stack[--sp];
    // Heuristic: large container likely to be tabview pages holder; prefer first big scrollable child
    if (!candidate && lv_obj_get_width(o) >= TFT_WIDTH-8 && lv_obj_get_height(o) >= TFT_HEIGHT-8 && lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE)) {
      candidate = o;
    }
    uint32_t cnt = lv_obj_get_child_cnt(o);
    for (uint32_t i=0;i<cnt && sp<16;i++) stack[sp++] = lv_obj_get_child(o,i);
  }
  if (candidate) {
    // Emulate a left swipe by sending a gesture dir to the active indev
    Serial.println("[Fallback] Setup screen CLICK -> emulate next-tab gesture");
    // If your SQS uses TabView with gestures enabled, a left gesture should advance.
    // We can also try to send a KEY RIGHT if a group existed; for now we just log.
  }
}

// Recursively add navigation handlers and gesture bubbling to all descendants of a root
static void add_nav_handlers_deep(lv_obj_t* root) {
  if (!root) return;
  uint32_t cnt = lv_obj_get_child_cnt(root);
  for (uint32_t i = 0; i < cnt; ++i) {
    lv_obj_t* c = lv_obj_get_child(root, i);
    if (!c) continue;
    // Ensure gestures bubble up from every container
    lv_obj_add_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
    // Make sure our navigator sees motion and release on any child
    lv_obj_add_event_cb(c, nav_to_setup_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(c, nav_to_setup_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(c, nav_to_setup_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(c, nav_to_setup_cb, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_add_event_cb(c, nav_to_setup_cb, LV_EVENT_GESTURE, NULL);
    // Debug logger so we can see which widget actually got the events
    lv_obj_add_event_cb(c, lv_debug_event_cb, LV_EVENT_ALL, NULL);
    // Recurse into grandchildren
    add_nav_handlers_deep(c);
  }
}

// Fallback navigation: go to Setup on button click or down-swipe
// Helper: check if obj is a descendant (or self) of ancestor

static bool is_descendant_of(lv_obj_t* obj, lv_obj_t* ancestor) {
  if (!obj || !ancestor) return false;
  lv_obj_t* cur = obj;
  while (cur) {
    if (cur == ancestor) return true;
    cur = lv_obj_get_parent(cur);
  }
  return false;
}

static bool point_in_obj(lv_obj_t* obj, lv_coord_t x, lv_coord_t y) {
  if (!obj) return false;
  lv_area_t a; lv_obj_get_coords(obj, &a); // absolute (screen) coords in LVGL v8
  return (x >= a.x1 && x <= a.x2 && y >= a.y1 && y <= a.y2);
}

static void nav_to_setup_cb(lv_event_t* e) {
  // Track press/release points and also the full motion envelope during a touch
  static lv_point_t s_press_pt = {0,0};
  static lv_point_t s_release_pt = {0,0};
  static uint32_t   s_press_ms = 0;
  static bool       s_have_press = false;
  static int16_t    s_min_x = 0, s_max_x = 0, s_min_y = 0, s_max_y = 0; // motion envelope per gesture

  lv_event_code_t code = lv_event_get_code(e);
  lv_obj_t* target = lv_event_get_target(e);

  if (code == LV_EVENT_PRESSED) {
    lv_indev_t* indev = lv_indev_get_act();
    if (indev) {
      lv_indev_get_point(indev, &s_press_pt);
      s_release_pt = s_press_pt;
      s_press_ms = millis();
      s_have_press = true;
      s_min_x = s_max_x = s_press_pt.x;
      s_min_y = s_max_y = s_press_pt.y;
      //Serial.printf("[NAV] PRESSED at (%d,%d) target=%p\n", (int)s_press_pt.x, (int)s_press_pt.y, (void*)target);
    }
    return;
  }

  if (code == LV_EVENT_PRESSING) {
    if (!s_have_press) return;
    lv_indev_t* indev = lv_indev_get_act();
    if (indev) {
      lv_point_t p; lv_indev_get_point(indev, &p);
      if (p.x < s_min_x) s_min_x = p.x; if (p.x > s_max_x) s_max_x = p.x;
      if (p.y < s_min_y) s_min_y = p.y; if (p.y > s_max_y) s_max_y = p.y;
    }
    return;
  }

  if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
    lv_indev_t* indev = lv_indev_get_act();
    if (indev) lv_indev_get_point(indev, &s_release_pt);
    //Serial.printf(code == LV_EVENT_PRESS_LOST ?
    //              "[NAV] PRESS_LOST at (%d,%d) target=%p\n" :
    //              "[NAV] RELEASED at (%d,%d) target=%p\n",
    //              (int)s_release_pt.x, (int)s_release_pt.y, (void*)target);
  }

  // --- SWIPE-FIRST: decide using the *total* motion envelope, not just release-press vector ---
  if ((code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) && s_have_press) {
    int dx_total = (int)s_max_x - (int)s_min_x;
    int dy_total = (int)s_max_y - (int)s_min_y;
    int dy_signed = (int)s_release_pt.y - (int)s_press_pt.y;
    uint32_t dt = millis() - s_press_ms;

    bool on_status = false; 
    for (lv_obj_t* cur = target; cur; cur = lv_obj_get_parent(cur)) { 
      if (cur == ui_screen_status) { on_status = true; break; } 
    }
    //Serial.printf("[NAV] Swipe envelope dx=%d dy=%d dy_signed=%d dt=%lu on_status=%d\n", dx_total, dy_total, dy_signed, (unsigned long)dt, (int)on_status);

    const int THRESH_TOTAL = 16;     // lower required overall vertical travel
    const int DOMINANCE    = 2;      // vertical >= 2x horizontal
    const uint32_t MAX_DT  = 1100;   // allow a slightly longer gesture

    if (on_status && dy_total >= THRESH_TOTAL && dy_total >= DOMINANCE * dx_total && dy_signed > 0 && dt <= MAX_DT) {
      //Serial.println("[NAV] Swipe-down -> Setup (envelope)");
      _ui_screen_change(&ui_screen_setup, LV_SCR_LOAD_ANIM_MOVE_BOTTOM, 250, 0, NULL);
      s_have_press = false;
      return;
    }

    // Horizontal swipe on Status: change pages (left = next, right = previous)
    const int H_THRESH_TOTAL = 16;     // overall horizontal travel threshold
    const int H_DOMINANCE    = 2;      // horizontal must dominate vertical
    const uint32_t H_MAX_DT  = 1100;   // same timing window
    int dx_signed = (int)s_release_pt.x - (int)s_press_pt.x;
    if (on_status && dx_total >= H_THRESH_TOTAL && dx_total >= H_DOMINANCE * dy_total && dt <= H_MAX_DT) {
      if (dx_signed < 0) {
        //Serial.println("[NAV] Swipe-left -> switch_next_page()");
        switch_next_page(e);
      } else if (dx_signed > 0) {
        //Serial.println("[NAV] Swipe-right -> switch_previous_page()");
        switch_previous_page(e);
      }
      s_have_press = false;
      return;
    }
    // Not a swipe; fall through to click handling below
  }

  // Prefer explicit hit on the Network Setup button by rectangle test on CLICK/RELEASE
  if (code == LV_EVENT_CLICKED || code == LV_EVENT_SHORT_CLICKED || code == LV_EVENT_RELEASED) {
    auto clicked_status_button = [&](const lv_point_t& p)->bool {
      if (!ui_status_button_networksetup) return false;
      lv_area_t br; lv_obj_get_coords(ui_status_button_networksetup, &br);
      bool inside = (p.x >= br.x1 && p.x <= br.x2 && p.y >= br.y1 && p.y <= br.y2);
      //Serial.printf("[NAV] BtnRect=[%d,%d]-[%d,%d] test=(%d,%d) -> %s\n",
      //              br.x1, br.y1, br.x2, br.y2, (int)p.x, (int)p.y, inside?"inside":"outside");
      return inside;
    };

    if (s_have_press && clicked_status_button(s_press_pt)) {
      // Serial.println("[NAV] Direct hit (by PRESS point) -> Setup");
      _ui_screen_change(&ui_screen_setup, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, NULL);
      s_have_press = false;
      return;
    }
    if (clicked_status_button(s_release_pt)) {
      // Serial.println("[NAV] Direct hit (by RELEASE point) -> Setup");
      _ui_screen_change(&ui_screen_setup, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, NULL);
      s_have_press = false;
      return;
    }
    if (is_descendant_of(target, ui_status_button_networksetup)) {
      // Serial.println("[NAV] Status button (or child) clicked -> Setup");
      _ui_screen_change(&ui_screen_setup, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, NULL);
      s_have_press = false;
      return;
    }
  }

  // Native LVGL gesture: only from the status screen
  if (code == LV_EVENT_GESTURE) {
    bool on_status = false; 
    for (lv_obj_t* cur = target; cur; cur = lv_obj_get_parent(cur)) { 
      if (cur == ui_screen_status) { on_status = true; break; } 
    }
    if (!on_status) return;
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
    // Serial.print("[NAV] LVGL gesture dir="); Serial.println((int)dir);
    if (dir == LV_DIR_BOTTOM) {
      // Serial.println("[NAV] Swipe-down (LVGL) -> Setup");
      _ui_screen_change(&ui_screen_setup, LV_SCR_LOAD_ANIM_MOVE_BOTTOM, 250, 0, NULL);
      s_have_press = false;
      return;
    } else if (dir == LV_DIR_LEFT) {
      // Serial.println("[NAV] Swipe-left (LVGL) -> switch_next_page()");
      switch_next_page(e);
      s_have_press = false;
      return;
    } else if (dir == LV_DIR_RIGHT) {
      // Serial.println("[NAV] Swipe-right (LVGL) -> switch_previous_page()");
      switch_previous_page(e);
      s_have_press = false;
      return;
    }
  }
}

// SOUNDER and RTC
#include "accessory.h"
#include "mqtt.h"
#include "nes_audio.h"

TFT_eSPI tft; // TFT_eSPI instance; resolution configured by setup header (GC9A01 240x240)

CST816S touch(TOUCH_SDA_PIN, TOUCH_SCL_PIN, TOUCH_RST_PIN, TOUCH_IRQ_PIN);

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

#ifndef TOUCH_RAW_MAX_X
#define TOUCH_RAW_MAX_X 4095
#endif
#ifndef TOUCH_RAW_MAX_Y
#define TOUCH_RAW_MAX_Y 4095
#endif

#if TOUCH_DEBUG
static bool s_lastTouched = false;
static uint32_t s_touchCount = 0;
static lv_obj_t* s_touchDot = nullptr;
#else
static lv_obj_t* s_touchDot = nullptr;
#endif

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
    static bool s_loggedThisPress = false;
    // The CST816S driver raises an IRQ and sets an internal flag; available() polls & clears it
    bool touched = touch.available();

#if TOUCH_DEBUG
    if (touched && !s_lastTouched) s_touchCount++;
#endif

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
        uint16_t raw_x = touch.data.x;
        uint16_t raw_y = touch.data.y;
        // Track raw range
        if (raw_x < s_raw_min_x) s_raw_min_x = raw_x;
        if (raw_y < s_raw_min_y) s_raw_min_y = raw_y;
        if (raw_x > s_raw_max_x) s_raw_max_x = raw_x;
        if (raw_y > s_raw_max_y) s_raw_max_y = raw_y;
        #if TOUCH_DEBUG
        if (!s_loggedThisPress) {
          Serial.print("[Touch] RAW x="); Serial.print(raw_x);
          Serial.print(" y="); Serial.print(raw_y);
          Serial.print(" | seenX=["); Serial.print(s_raw_min_x); Serial.print(","); Serial.print(s_raw_max_x);
          Serial.print("] seenY=["); Serial.print(s_raw_min_y); Serial.print(","); Serial.print(s_raw_max_y);
          Serial.print("] rot="); Serial.print(detectedRotation);
          Serial.print(" tft="); Serial.print(TFT_WIDTH); Serial.print("x"); Serial.println(TFT_HEIGHT);
          s_loggedThisPress = true;
        }
        #endif
        // Ignore obvious bogus coordinates (some firmwares report 0,0 when noise)
        static uint16_t last_x = 0xFFFF, last_y = 0xFFFF;
        if (raw_x == 0 && raw_y == 0 && last_x == 0 && last_y == 0) {
            data->state = LV_INDEV_STATE_REL; // treat as no-touch
            return;
        }
        last_x = raw_x; last_y = raw_y;

        // Use driver-provided pixel coordinates directly (CST816S already reports pixels)
        uint16_t sx = raw_x;
        uint16_t sy = raw_y;
        // clamp to screen bounds
        if (sx >= TFT_WIDTH)  sx = TFT_WIDTH  - 1;
        if (sy >= TFT_HEIGHT) sy = TFT_HEIGHT - 1;

        switch (detectedRotation) {
            case 0: data->point.x = sx;                  data->point.y = sy;                   break;
            case 1: data->point.x = sy;                  data->point.y = TFT_HEIGHT - 1 - sx;  break;
            case 2: data->point.x = TFT_WIDTH - 1 - sx;  data->point.y = TFT_HEIGHT - 1 - sy;  break;
            case 3: data->point.x = TFT_HEIGHT - 1 - sy; data->point.y = sx;                    break;
            default: data->point.x = sx;                 data->point.y = sy;                   break;
        }
        if (data->point.x >= TFT_WIDTH)  data->point.x = TFT_WIDTH - 1;
        if (data->point.y >= TFT_HEIGHT) data->point.y = TFT_HEIGHT - 1;
#if TOUCH_DEBUG
        Serial.print(" -> MAPPED x="); Serial.print(data->point.x);
        Serial.print(" y="); Serial.println(data->point.y);
        // Draw/Move a tiny dot where the touch is
        if (s_touchDot) {
            lv_obj_clear_flag(s_touchDot, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(s_touchDot, data->point.x - 3, data->point.y - 3);
        }
#endif
#if TOUCH_DEBUG
        Serial.print("[Touch] press mapped=("); Serial.print(data->point.x);
        Serial.print(","); Serial.print(data->point.y); Serial.println(")");
#endif
 #if TOUCH_COORD_OVERLAY
        if (!s_touchLabel) {
          s_touchLabel = lv_label_create(lv_scr_act());
          lv_obj_set_style_text_opa(s_touchLabel, LV_OPA_COVER, 0);
          lv_obj_set_style_text_color(s_touchLabel, lv_color_hex(0xFFFFFF), 0);
          lv_obj_set_style_bg_opa(s_touchLabel, LV_OPA_60, 0);
          lv_obj_set_style_bg_color(s_touchLabel, lv_color_hex(0x000000), 0);
          lv_obj_set_style_pad_all(s_touchLabel, 4, 0);
          lv_obj_set_style_radius(s_touchLabel, 4, 0);
          // Do not intercept touches
          lv_obj_add_flag(s_touchLabel, LV_OBJ_FLAG_ADV_HITTEST);
          lv_obj_add_event_cb(s_touchLabel, passthrough_hit_test_cb, LV_EVENT_HIT_TEST, NULL);
          // Place at center-left (a bit inset from the edge)
          lv_obj_align(s_touchLabel, LV_ALIGN_LEFT_MID, 6, 0);
        }
        char buf[48];
        snprintf(buf, sizeof(buf), "x=%u y=%u", (unsigned)data->point.x, (unsigned)data->point.y);
        lv_label_set_text(s_touchLabel, buf);
        lv_obj_align(s_touchLabel, LV_ALIGN_LEFT_MID, 6, 0);
        lv_obj_clear_flag(s_touchLabel, LV_OBJ_FLAG_HIDDEN);
        // also show the dot even if TOUCH_DEBUG is off
        if (!s_touchDot) {
          s_touchDot = lv_obj_create(lv_scr_act());
          lv_obj_set_size(s_touchDot, 6, 6);
          lv_obj_set_style_bg_color(s_touchDot, lv_color_hex(0xFF0000), 0);
          lv_obj_set_style_radius(s_touchDot, 3, 0);
          // Do not intercept touches
          lv_obj_add_flag(s_touchDot, LV_OBJ_FLAG_ADV_HITTEST);
          lv_obj_add_event_cb(s_touchDot, passthrough_hit_test_cb, LV_EVENT_HIT_TEST, NULL);
        }
        lv_obj_set_pos(s_touchDot, data->point.x - 3, data->point.y - 3);
        lv_obj_clear_flag(s_touchDot, LV_OBJ_FLAG_HIDDEN);
#endif
#if TOUCH_FORCE_NAV_TEST
        static uint32_t s_lastNav = 0;
        if (millis() - s_lastNav > 1000) { // avoid spamming
          _ui_screen_change(&ui_screen_setup, LV_SCR_LOAD_ANIM_FADE_ON, 250, 0, NULL);
          Serial.println("[Diag] Forced nav to Setup screen");
          s_lastNav = millis();
        }
#endif
    }
    else {
#if TOUCH_COORD_OVERLAY
      if (s_touchLabel) lv_obj_add_flag(s_touchLabel, LV_OBJ_FLAG_HIDDEN);
      if (s_touchDot)   lv_obj_add_flag(s_touchDot, LV_OBJ_FLAG_HIDDEN);
#endif
      // allow RAW print again on next press
      s_loggedThisPress = false;
    }

#if TOUCH_DEBUG
    if (!touched && s_lastTouched && s_touchDot) {
        lv_obj_add_flag(s_touchDot, LV_OBJ_FLAG_HIDDEN);
    }
    s_lastTouched = touched;
#endif

}

//------------------------------------------------------
#if IMU_DEBUG_OVERLAY
static void imu_debug_overlay_tick() {
  // Update at ~10 Hz
  if (millis() - s_lastImuUpdate < 100) return;
  s_lastImuUpdate = millis();

  if (!mpu_install) {
    // If IMU not present, hide the overlay if it exists
    if (s_imuLabel) lv_obj_add_flag(s_imuLabel, LV_OBJ_FLAG_HIDDEN);
    return;
  }

  float a[3] = {0}, g[3] = {0};
  QMI8658_read_xyz(a, g, nullptr);  // accel [g] and gyro [dps] depending on vendor lib

  // Compute pitch/roll from accelerometer (simple tilt estimate in degrees)
  const float rad2deg = 57.2957795f;
  float ax = a[0], ay = a[1], az = a[2];
  float roll  = atan2f(ay, az) * rad2deg;                    // rotation around X
  float pitch = atan2f(-ax, sqrtf(ay*ay + az*az)) * rad2deg; // rotation around Y
  // Yaw requires magnetometer or gyro integration; show instantaneous gyro Z instead
  float yaw_dps = g[2];

  if (!s_imuLabel) {
    s_imuLabel = lv_label_create(lv_scr_act());
    lv_obj_set_style_text_opa(s_imuLabel, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(s_imuLabel, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(s_imuLabel, LV_OPA_60, 0);
    lv_obj_set_style_bg_color(s_imuLabel, lv_color_hex(0x000000), 0);
    lv_obj_set_style_pad_all(s_imuLabel, 4, 0);
    lv_obj_set_style_radius(s_imuLabel, 4, 0);
    // Do not intercept touches
    lv_obj_add_flag(s_imuLabel, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_event_cb(s_imuLabel, passthrough_hit_test_cb, LV_EVENT_HIT_TEST, NULL);
    // Place at center-left (similar to old touch overlay)
    lv_obj_align(s_imuLabel, LV_ALIGN_LEFT_MID, 6, 0);
  }

  char buf[96];
  // Show address and roll/pitch/yaw for field debug
  snprintf(buf, sizeof(buf),
           "IMU 0x%02X\nRoll: % .1f°\nPitch: % .1f°\nYaẇ: % .1f dps",
           (unsigned)g_qmi_addr,
           (double)roll, (double)pitch, (double)yaw_dps);
  lv_label_set_text(s_imuLabel, buf);
  lv_obj_align(s_imuLabel, LV_ALIGN_LEFT_MID, 6, 0);
  lv_obj_clear_flag(s_imuLabel, LV_OBJ_FLAG_HIDDEN);
}
#endif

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


  //init TFT
  Serial.println("Init TFT...");
  tft.begin();
  Serial.println("TFT OK");
  tft.setRotation(TFT_ROTATION);
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);

  mpu_init(I2C_SDA_PIN, I2C_SCL_PIN);
  pinMode(TOUCH_IRQ_PIN, INPUT_PULLUP); // many CST816S boards use active-low IRQ
  // Some libs require pins on begin; safe to pass explicitly
  // CST816S begin() takes only the interrupt mode; pins are set via constructor
  touch.begin(FALLING);  // most CST816S boards use active-low IRQ
  if (!touch.available()) {
    Serial.println("[Touch] init done; waiting for first touch...");
  }

  // LVGL display buffers
  static lv_color_t buf1[TFT_WIDTH * 40];  // Buffer for 40 rows (~19.2 KB)
  static lv_color_t buf2[TFT_WIDTH * 40];  // Optional second buffer for double-buffering
  static lv_disp_draw_buf_t draw_buf;
  lv_init();
#if defined(LV_USE_GESTURE) && (LV_USE_GESTURE == 0)
#warning "LV_USE_GESTURE is disabled; enabling gestures requires LV_USE_GESTURE 1 in lv_conf.h"
  Serial.println("[WARN] LV_USE_GESTURE disabled in lv_conf.h; swipe will not work");
#endif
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

#if TOUCH_DEBUG
  Serial.print("[Touch] IRQ pin="); Serial.print(TOUCH_IRQ_PIN);
  Serial.print("  rotation="); Serial.println(TFT_ROTATION);
#endif

  ui_init();

  // --- Ensure gestures bubble from first-level children of the status screen ---
  if (ui_screen_status) {
    uint32_t n = lv_obj_get_child_cnt(ui_screen_status);
    for (uint32_t i = 0; i < n; ++i) {
      lv_obj_t* c = lv_obj_get_child(ui_screen_status, i);
      // Let gestures bubble through these containers
      lv_obj_add_flag(c, LV_OBJ_FLAG_GESTURE_BUBBLE);
      // Also listen for gestures directly on these children
      lv_obj_add_event_cb(c, nav_to_setup_cb, LV_EVENT_GESTURE, NULL);
    }
  }

  if (ui_screen_status) {
    lv_obj_add_flag(ui_screen_status, LV_OBJ_FLAG_GESTURE_BUBBLE);
  }
  if (ui_status_button_networksetup) {
    lv_obj_add_flag(ui_status_button_networksetup, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(ui_status_button_networksetup, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_clear_flag(ui_status_button_networksetup, LV_OBJ_FLAG_ADV_HITTEST); // normal hit-test
  }

  // Also add gesture bubble to the active screen so touches aren't eaten by a parent
  lv_obj_add_flag(lv_scr_act(), LV_OBJ_FLAG_GESTURE_BUBBLE);

  // Serial.printf("[UI] status_screen=%p valid=%d, net_btn=%p valid=%d, setup_screen=%p valid=%d\n",
  //               ui_screen_status, (int)lv_obj_is_valid(ui_screen_status),
  //               ui_status_button_networksetup, (int)lv_obj_is_valid(ui_status_button_networksetup),
  //               ui_screen_setup, (int)lv_obj_is_valid(ui_screen_setup));
  if (ui_screen_status) {
  //  debug_dump_screen_tree("Status screen tree", ui_screen_status);
  }

  // Attach verbose LVGL event logger to help diagnose whether events fire
  // if (ui_screen_status) {
  //   lv_obj_add_event_cb(ui_screen_status, lv_debug_event_cb, LV_EVENT_ALL, NULL);
  // }
  // if (ui_status_button_networksetup) {
  //   lv_obj_add_event_cb(ui_status_button_networksetup, lv_debug_event_cb, LV_EVENT_ALL, NULL);
  // }
  // Serial.println("[DBG] Event logger attached to status screen and networksetup button");

  // Log events on the Setup screen too and dump its object tree
  // if (ui_screen_setup) {
  //   lv_obj_add_event_cb(ui_screen_setup, lv_debug_event_cb, LV_EVENT_ALL, NULL);
  //   debug_dump_screen_tree("Setup screen tree", ui_screen_setup);
  // } else {
  //   Serial.println("[DBG] ui_screen_setup is NULL");
  // }

  // Discover Setup tab containers (header ~240x50, pages ~240x190)
  if (ui_screen_setup) {
    g_setup_header = find_obj_by_size(ui_screen_setup, 240, 50, 8, 8);
    g_setup_pages  = find_pages_container(ui_screen_setup);
    if (g_setup_pages) g_setup_tab_count = (int)lv_obj_get_child_cnt(g_setup_pages);
    Serial.printf("[TAB] header=%p pages=%p tabs=%d\n", g_setup_header, g_setup_pages, g_setup_tab_count);
    if (g_setup_pages) {
      // Make sure the pages container scrolls only horizontally and snaps per page
      lv_obj_set_scroll_dir(g_setup_pages, LV_DIR_HOR);
#if LVGL_VERSION_MAJOR >= 8
      lv_obj_set_scroll_snap_x(g_setup_pages, LV_SCROLL_SNAP_START);
#endif
      // Let gestures propagate so the container receives them even if a child consumes PRESS
      lv_obj_add_flag(g_setup_pages, LV_OBJ_FLAG_GESTURE_BUBBLE);
    }
    if (g_setup_header) {
      // Ensure header receives clicks and lets them bubble if needed
      lv_obj_add_flag(g_setup_header, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_flag(g_setup_header, LV_OBJ_FLAG_GESTURE_BUBBLE);
    }
    if (g_setup_header) {
      lv_obj_add_flag(g_setup_header, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(g_setup_header, setup_header_click_cb, LV_EVENT_CLICKED, NULL);
      // Serial.println("[Bind] setup header CLICK -> set tab");
    }
    if (g_setup_pages) {
      lv_obj_add_event_cb(g_setup_pages, setup_pages_gesture_cb, LV_EVENT_GESTURE, NULL);
      // Serial.println("[Bind] setup pages GESTURE -> change tab");
    }
  }

  // Ensure critical event bindings exist (redundant if SQS already added them)
  if (ui_status_button_networksetup) {
    lv_obj_add_event_cb(ui_status_button_networksetup, ui_event_status_button_networksetup, LV_EVENT_ALL, NULL);
    // Serial.println("[Bind] ui_status_button_networksetup -> ui_event_status_button_networksetup");
  } else {
    // Serial.println("[Bind] ui_status_button_networksetup is NULL");
  }
  if (ui_screen_status) {
    lv_obj_add_event_cb(ui_screen_status, ui_event_screen_status, LV_EVENT_ALL, NULL);
    // Serial.println("[Bind] ui_screen_status -> ui_event_screen_status");
  } else {
    // Serial.println("[Bind] ui_screen_status is NULL");
  }

  // Fallback: wire direct handlers in case SQS handlers are missing/renamed
  if (ui_status_button_networksetup) {
    // Receive clicks from the button and its child label/icon
    lv_obj_add_event_cb(ui_status_button_networksetup, nav_to_setup_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(ui_status_button_networksetup, nav_to_setup_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(ui_status_button_networksetup, nav_to_setup_cb, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(ui_status_button_networksetup, nav_to_setup_cb, LV_EVENT_CLICKED, NULL);
    Serial.println("[Bind] nav: networksetup button -> nav_to_setup_cb (press/release/click)");
  }
  if (ui_screen_status) {
    // Full-screen press/release to support manual swipe detection; handle PRESS_LOST;
    // track PRESSING to build a motion envelope; and LVGL gesture if enabled.
    lv_obj_add_event_cb(ui_screen_status, nav_to_setup_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(ui_screen_status, nav_to_setup_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(ui_screen_status, nav_to_setup_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(ui_screen_status, nav_to_setup_cb, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_add_event_cb(ui_screen_status, nav_to_setup_cb, LV_EVENT_GESTURE, NULL);
    Serial.println("[Bind] nav: status screen -> nav_to_setup_cb (pressed/pressing/released/press_lost/gesture)");
  }

  // Also bind handlers deeply on all descendants so overlays/containers can't block swipe detection
  if (ui_screen_status) {
    Serial.println("[Bind] deep: binding nav+logger to all status descendants");
    add_nav_handlers_deep(ui_screen_status);
  }

#if TOUCH_DEBUG
  if (!s_touchDot) {
    s_touchDot = lv_obj_create(lv_scr_act());
    lv_obj_set_size(s_touchDot, 6, 6);
    lv_obj_set_style_bg_color(s_touchDot, lv_color_hex(0xFF0000), 0);
    lv_obj_set_style_radius(s_touchDot, 3, 0);
    lv_obj_add_flag(s_touchDot, LV_OBJ_FLAG_HIDDEN);
  }
#endif

 // lv_label_set_text(ui_status_label_printstage,"Idle"); //test swing
}

//------------------------------------------------------
void loop() {

  lv_timer_handler();
#if IMU_DEBUG_OVERLAY
  imu_debug_overlay_tick();
#endif
  autoDim();
  wm.process();
  wifi_status();
  mqtt_handler();
  update_clock();
  idle_animation();
  print_animation();

#if TOUCH_DEBUG
  delay(1); // keep serial responsive without impacting LVGL too much
#endif
}
//------------------------------------------------------