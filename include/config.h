#pragma once

#include <Arduino.h>

static constexpr int PIN_IN1 = 25;
static constexpr int PIN_IN2 = 26;
static constexpr int PIN_SLEEP = 27;
static constexpr int PIN_BUTTON = 13;

static constexpr uint32_t BIPOLAR_PWM_HZ = 200;
static constexpr uint32_t BIPOLAR_PERIOD_US = 1000000UL / BIPOLAR_PWM_HZ;
// Default hardware on-time ceiling (% of bipolar period). Runtime-adjustable in Settings.
static constexpr uint8_t DEFAULT_MAX_DUTY_PERCENT = 90;
static constexpr uint8_t MAX_DUTY_PERCENT_MIN = 5;
static constexpr uint8_t MAX_DUTY_PERCENT_MAX = 100;

static constexpr uint32_t BUTTON_DEBOUNCE_MS = 40;
static constexpr uint32_t BUTTON_LONG_PRESS_MS = 2000;
static constexpr uint32_t BOOT_AP_HOLD_MS = 2000;
static constexpr uint32_t BOOT_AP_PULSE_ON_MS = 180;
static constexpr uint32_t BOOT_AP_PULSE_OFF_MS = 220;
static constexpr uint32_t BOOT_AP_PAUSE_BEFORE_SHOW_MS = 2000;

// Temporary setup hotspot timeouts
static constexpr uint32_t AP_IDLE_AFTER_DISCONNECT_MS = 10UL * 60UL * 1000UL;
static constexpr uint32_t AP_IDLE_AFTER_HTTP_MS = 15UL * 60UL * 1000UL;

static constexpr uint32_t SERIAL_BAUD = 115200;

static constexpr char AP_SSID[] = "xmas.net";
static constexpr char AP_PASSWORD[] = "siw-zeek-falk";
static constexpr uint8_t AP_CHANNEL = 1;
static constexpr uint8_t AP_MAX_CLIENTS = 4;
static constexpr char MDNS_HOSTNAME[] = "xmas";

static constexpr uint16_t WEB_PORT = 80;
static constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 15000;
// After a failed or dropped home Wi‑Fi join, wait this long before trying again.
static constexpr uint32_t WIFI_RETRY_MS = 10000;

// Brightness curve: 1.0 = straight (old behaviour), higher = gentler low end.
static constexpr float DEFAULT_BRIGHTNESS_GAMMA = 2.2f;
static constexpr float BRIGHTNESS_GAMMA_MIN = 1.0f;
static constexpr float BRIGHTNESS_GAMMA_MAX = 3.0f;

// Bump when shipping web/heap fixes so the UI can prove the page isn't cached.
static constexpr char FIRMWARE_VERSION[] = "2.1.3";

static constexpr uint8_t EFFECT_TYPE_COUNT = 9;
static constexpr uint8_t EFFECT_PARAM_COUNT = 6;
static constexpr uint32_t EFFECT_FADE_MS = 300;
static constexpr uint16_t EFFECT_DURATION_MIN_SEC = 1;
static constexpr uint16_t EFFECT_DURATION_MAX_SEC = 600;

// Sequence: RAM ~64 bytes per entry, saved file ~250 bytes per entry.
static constexpr uint8_t SEQ_MAX_ENTRIES = 50;
static constexpr uint8_t SEQ_NAME_MAX = 24;
static constexpr uint32_t SEQ_JSON_MAX_BYTES = 32768;

// Button-chosen mode is written to memory this long after the last press.
static constexpr uint32_t MODE_PERSIST_DELAY_MS = 2000;
static constexpr uint32_t BUTTON_DOUBLE_PRESS_MS = 400;
