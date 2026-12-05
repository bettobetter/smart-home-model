#pragma once

#include "secrets.h"

// Camera profile verified by user's CameraCheck log: PID 0x3660, 8MB PSRAM,
// repeated 320x240 FRAME_OK. External GPIO allocation is selected below.
// Keep hardware disabled until external wiring and supplies have been checked.
constexpr bool HARDWARE_CONFIRMED = true;

// Project GPIO allocation. No SD/MMC; GPIO48 input only; GPIO2 may share onboard LED.
constexpr int PIN_LDR = 42; // LM393 DO/OUT; GPIO41 is now unused
constexpr bool LDR_DARK_IS_HIGH = true; // flip if covered sensor reports DAY
constexpr int PIN_TEMP = 14, PIN_GAS_ADC = 1;
constexpr int PIN_TRIG = 21, PIN_ECHO = 47;
constexpr int PIN_SERVO = 38, PIN_FAN = 39;
constexpr int PIN_LIGHT = 40, PIN_BUZZER = 2, PIN_BUTTON = 48;
constexpr bool LIGHT_ACTIVE_HIGH = true;
constexpr bool LIGHT_ON_WHEN_DARK = true; // latest request: NIGHT on, DAY off
constexpr bool FAN_ACTIVE_HIGH = true;
constexpr bool BUZZER_ACTIVE_HIGH = false; // active buzzer module, not passive piezo
// Confirmed: BOTH activation and hold range are 5 cm.
constexpr float DOOR_NEAR_CM = 5;
constexpr uint32_t DOOR_HOLD_MS = 1000;
constexpr int SERVO_CLOSED_DEG = 0, SERVO_OPEN_DEG = 90;
constexpr int SERVO_MIN_US = 500, SERVO_MAX_US = 2500;
constexpr uint32_t TEMP_INTERVAL_MS = 2000;
// true matches this supervised model: no echo counts as no object within 5cm.
// A failed sensor is indistinguishable; false holds open on missing readings.
constexpr bool CLOSE_ON_NO_ECHO = true;
// User-selected raw ADC thresholds, not ppm; check clean-air baseline.
constexpr int GAS_ON_RAW = 800; // STRICTLY greater than this value starts alarm
constexpr uint32_t GAS_WARMUP_MS = 0; // user requests decisions immediately
constexpr uint32_t GAS_BEEP_MS = 5000; // change this number to change n seconds
constexpr uint32_t GAS_PAUSE_MS = 2000; // silent interval between repeating bursts
constexpr uint32_t STREAM_FRAME_INTERVAL_MS = 100; // target <=10 frames/s

constexpr bool CAMERA_ENABLED = true;
// Set true ONLY if the ribbon camera has physically been unplugged (power off first).
constexpr bool CAMERA_PHYSICALLY_DISCONNECTED = false;
constexpr bool CAMERA_PINS_CONFIRMED = true;
constexpr int CAM_D0 = 11, CAM_D1 = 9, CAM_D2 = 8, CAM_D3 = 10;
constexpr int CAM_D4 = 12, CAM_D5 = 18, CAM_D6 = 17, CAM_D7 = 16;
constexpr int CAM_XCLK = 15, CAM_PCLK = 13, CAM_VSYNC = 6, CAM_HREF = 7;
constexpr int CAM_SDA = 4, CAM_SCL = 5, CAM_PWDN=-1, CAM_RESET=-1;
