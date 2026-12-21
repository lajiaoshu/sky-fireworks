/*
 * Winter Fireworks - ESP32-C6-LCD-1.3
 * display_config.h : pin mapping, geometry and tunable parameters.
 *
 * Pin numbers, SPI mode/clock and the ST7789V2 initialisation values below
 * are taken from Waveshare's official Arduino example:
 *   ESP32-C6-LCD-1.3_Demo/Arduino/examples/LVGL_Arduino/Display_ST7789.h/.cpp
 *   https://docs.waveshare.com/ESP32-C6-LCD-1.3/Arduino
 */
#pragma once

#include <stdint.h>

// ---------------------------------------------------------------------------
// Hardware (official Waveshare example)
// ---------------------------------------------------------------------------
#define WF_PIN_MISO   5
#define WF_PIN_MOSI   6
#define WF_PIN_SCLK   7
#define WF_PIN_LCD_CS 14
#define WF_PIN_LCD_DC 15
#define WF_PIN_LCD_RST 21
#define WF_PIN_BL     22
#define WF_SPI_FREQ   80000000L   // 80 MHz, SPI_MODE0, MSBFIRST

// MADCTL 0x70 is the "VERTICAL" value used by the official demo:
// MX|MV|ML, BGR bit = 0  -> RGB565, no red/blue swap.
// IMPORTANT: this stays at 0x70 for ALL four directions. Changing MADCTL on
// this ST7789 (240x320 controller, 240x240 panel) shifts which controller
// rows land on the visible panel and silently clips ~1/4 of the picture.
// Rotation is done in software on the framebuffer instead (WF_ROT below).
#define WF_MADCTL_VERTICAL 0x70

// Software rotation of the 240x240 frame (degrees clockwise). The four share
// packages are built with WF_ROT = 0 / 90 / 180 / 270. It is a pure bijection
// of the square buffer, so the full scene - rockets, shapes and the wide
// golden mega waterfall - is always complete on screen.
#ifndef WF_ROT
#define WF_ROT 0
#endif

// ---------------------------------------------------------------------------
// Screen / layout
// ---------------------------------------------------------------------------
#define WF_WIDTH  240
#define WF_HEIGHT 240

// The whole black sky is available to the fireworks. No ground, no keep-out
// rectangle: the scene is stars, a meteor now and then, and fireworks only.
#define WF_FIREWORKS_MAX_Y 236

// ---------------------------------------------------------------------------
// Tunables (edit here only)
// ---------------------------------------------------------------------------
#define MAX_FIREWORKS       3      // simultaneous rockets
#define MAX_PARTICLES       480    // static pool; room for dense spherical bursts
#define NORMAL_PARTICLE_CAP 430    // reserve 50 for the New Year event
#define MAX_STARS           96     // dense but dim star field
#define TARGET_FPS          20
#define BACKLIGHT_BRIGHTNESS 85    // 0..100, ledc duty = value * 10 / 1023

#define WF_ROCKET_TRAIL_LEN 9
#define WF_PENDING_BURSTS   6
#define WF_SPECIAL_STEPS    6
#define WF_PARTICLE_TRAIL   3      // trail samples for ordinary sparks
#define WF_MEGA_PARTICLES   330    // giant firework: use almost the whole pool
#define WF_UNFOLD_TICKS     15     // frames an outline firework takes to bloom

// Colours -------------------------------------------------------------------
// Extra colours used by the Sky: Children of the Light style fireworks.
#define WF_GREEN_STAR     wfRGB(170, 245, 130)
#define WF_GOLD_WARM      wfRGB(255, 214, 120)
#define WF_ROSE           wfRGB(255, 92, 130)

// ---------------------------------------------------------------------------
// RGB565 helpers. Stored in host uint16_t order; the Arduino_GFX data bus
// sends the high byte first (MSB_16_SET), so the panel sees RGB565 correctly.
// ---------------------------------------------------------------------------
static inline uint16_t wfRGB(uint8_t r, uint8_t g, uint8_t b)
{
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline uint16_t wfScale(uint16_t c, uint8_t k)
{
  uint8_t r = (uint8_t)((((c >> 11) & 0x1F) * k) >> 8);
  uint8_t g = (uint8_t)((((c >> 5) & 0x3F) * k) >> 8);
  uint8_t b = (uint8_t)(((c & 0x1F) * k) >> 8);
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t wfMix(uint16_t a, uint16_t b, uint8_t t)
{
  uint8_t ar = (uint8_t)((a >> 11) & 0x1F), ag = (uint8_t)((a >> 5) & 0x3F), ab = (uint8_t)(a & 0x1F);
  uint8_t br = (uint8_t)((b >> 11) & 0x1F), bg = (uint8_t)((b >> 5) & 0x3F), bb = (uint8_t)(b & 0x1F);
  uint8_t r = (uint8_t)(ar + (((int)br - ar) * t >> 8));
  uint8_t g = (uint8_t)(ag + (((int)bg - ag) * t >> 8));
  uint8_t bl = (uint8_t)(ab + (((int)bb - ab) * t >> 8));
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

static inline int wfClamp(int v, int lo, int hi)
{
  return v < lo ? lo : (v > hi ? hi : v);
}

/* 64-entry Q7 sine table; phase is 0..63. Avoids float math on RISC-V. */
static const int8_t WF_SIN_Q7[64] = {
   0, 12, 25, 37, 49, 60, 71, 81, 90, 98,106,112,117,122,125,126,
 127,126,125,122,117,112,106, 98, 90, 81, 71, 60, 49, 37, 25, 12,
   0,-12,-25,-37,-49,-60,-71,-81,-90,-98,-106,-112,-117,-122,-125,-126,
 -127,-126,-125,-122,-117,-112,-106, -98, -90, -81, -71, -60, -49, -37, -25, -12};

static inline int wfSin(int phase) { return WF_SIN_Q7[(uint16_t)phase & 63]; }

// Palette -------------------------------------------------------------------
#define WF_BLACK        wfRGB(0, 0, 0)
#define WF_STARLIGHT    wfRGB(238, 246, 255)
#define WF_ROCKET_WARM  wfRGB(255, 206, 110)
#define WF_SPARK_WHITE  wfRGB(252, 253, 255)
