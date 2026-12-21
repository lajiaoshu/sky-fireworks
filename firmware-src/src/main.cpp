/*
 * Winter Fireworks - ESP32-C6-LCD-1.3 firmware entry point.
 *
 * Hardware facts (Waveshare official Arduino example, Display_ST7789.*):
 *   MOSI=6  SCLK=7  CS=14  DC=15  RST=21  BL=22
 *   SPI 80 MHz, MSBFIRST, MODE0, RGB565, MADCTL=0x70 (vertical)
 * The ST7789V2 init table below is the official one, byte for byte.
 */
#include "main.h"

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "display_config.h"
#include "wf_canvas.h"
#include "wf_platform.h"
#include "scene.h"

// ---------------------------------------------------------------------------
// One RGB565 frame buffer: 240*240*2 = 115,200 bytes. No second full buffer.
// ---------------------------------------------------------------------------
static uint16_t gFrame[WF_WIDTH * WF_HEIGHT];
#if WF_ROT != 0
static uint16_t gRotFrame[WF_WIDTH * WF_HEIGHT];
#endif

class FbCanvas : public WfCanvas
{
public:
  explicit FbCanvas(uint16_t *buf) : buf(buf) {}

  void setPixel(int x, int y, uint16_t color) override
  {
    if ((unsigned)x < WF_WIDTH && (unsigned)y < WF_HEIGHT)
      buf[y * WF_WIDTH + x] = color;
  }

  void hLine(int x, int y, int w, uint16_t color) override
  {
    if (w <= 0 || (unsigned)y >= WF_HEIGHT) return;
    int x0 = wfClamp(x, 0, WF_WIDTH - 1);
    int x1 = wfClamp(x + w - 1, 0, WF_WIDTH - 1);
    uint16_t *p = buf + y * WF_WIDTH + x0;
    while (x0++ <= x1) *p++ = color;
  }

  void fillRect(int x, int y, int w, int h, uint16_t color) override
  {
    for (int k = 0; k < h; ++k) hLine(x, y + k, w, color);
  }

  void fillCircle(int cx, int cy, int r, uint16_t color) override
  {
    if (r <= 0) return;
    for (int dy = -r; dy <= r; ++dy)
    {
      int w = (int)(sqrtf((float)(r * r - dy * dy)) + 0.5f);
      hLine(cx - w, cy + dy, 2 * w + 1, color);
    }
  }

  void line(int x0, int y0, int x1, int y1, uint16_t color) override
  {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;)
    {
      setPixel(x0, y0, color);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }

private:
  uint16_t *buf;
};

// ---------------------------------------------------------------------------
// ST7789V2 with Waveshare's own init sequence and MADCTL, on top of
// Arduino_GFX's efficient bulk pixel pusher.
// ---------------------------------------------------------------------------
static const uint8_t WAVESHARE_ST7789_INIT[] = {
  BEGIN_WRITE,
  WRITE_COMMAND_8, 0x11,
  END_WRITE,
  DELAY, 120,

  BEGIN_WRITE,
  WRITE_C8_D8, 0x36, 0x70,          // VERTICAL, RGB (BGR bit clear)
  WRITE_C8_D8, 0x3A, 0x05,          // RGB565
  WRITE_C8_BYTES, 0xB0, 2, 0x00, 0xE8,
  WRITE_C8_BYTES, 0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,
  WRITE_C8_D8, 0xB7, 0x35,
  WRITE_C8_D8, 0xBB, 0x35,
  WRITE_C8_D8, 0xC0, 0x2C,
  WRITE_C8_D8, 0xC2, 0x01,
  WRITE_C8_D8, 0xC3, 0x13,
  WRITE_C8_D8, 0xC4, 0x20,
  WRITE_C8_D8, 0xC6, 0x0F,
  WRITE_C8_BYTES, 0xD0, 2, 0xA4, 0xA1,
  WRITE_C8_D8, 0xD6, 0xA1,
  WRITE_C8_BYTES, 0xE0, 14,
    0xF0,0x00,0x04,0x04,0x04,0x05,0x29,0x33,0x3E,0x38,0x12,0x12,0x28,0x30,
  WRITE_C8_BYTES, 0xE1, 14,
    0xF0,0x07,0x0A,0x0D,0x0B,0x07,0x28,0x33,0x3E,0x36,0x14,0x14,0x29,0x32,
  WRITE_COMMAND_8, 0x21,            // INVON, exactly as the Waveshare demo
  END_WRITE,

  DELAY, 120,

  BEGIN_WRITE,
  WRITE_COMMAND_8, 0x11,
  END_WRITE,
  DELAY, 120,
  BEGIN_WRITE,
  WRITE_COMMAND_8, 0x29,            // DISPON
  END_WRITE
};

class WaveshareST7789 : public Arduino_ST7789
{
public:
  WaveshareST7789(Arduino_DataBus *bus, int8_t rst, uint8_t r,
                  bool ips, int16_t w, int16_t h)
    : Arduino_ST7789(bus, rst, r, ips, w, h) {}

  bool begin(int32_t speed = GFX_NOT_DEFINED) override
  {
    _override_datamode = SPI_MODE0;   // official example uses SPI_MODE0
    return Arduino_TFT::begin(speed);
  }

  void setRotation(uint8_t r) override
  {
    Arduino_TFT::setRotation(r);
    _bus->beginWrite();
    _bus->writeC8D8(0x36, WF_MADCTL_VERTICAL);
    _bus->endWrite();
  }

  void flush(uint16_t *pixels)
  {
    startWrite();
    writeAddrWindow(0, 0, WF_WIDTH, WF_HEIGHT);
#if WF_ROT == 0
    _bus->writePixels(pixels, (uint32_t)WF_WIDTH * WF_HEIGHT);
#else
    // Rotate the square framebuffer in software. This is a pure bijection of
    // the 240x240 grid: every source pixel lands on exactly one destination,
    // so nothing is clipped - unlike changing MADCTL on this 240x320 controller.
    // WF_ROT is degrees clockwise as seen by the viewer.
    for (int y = 0; y < WF_HEIGHT; ++y)
    {
      for (int x = 0; x < WF_WIDTH; ++x)
      {
        int dx, dy;
#if WF_ROT == 90
        dx = WF_HEIGHT - 1 - y; dy = x;
#elif WF_ROT == 180
        dx = WF_WIDTH - 1 - x;  dy = WF_HEIGHT - 1 - y;
#else // WF_ROT == 270
        dx = y;                 dy = WF_WIDTH - 1 - x;
#endif
        gRotFrame[dy * WF_WIDTH + dx] = pixels[y * WF_WIDTH + x];
      }
    }
    _bus->writePixels(gRotFrame, (uint32_t)WF_WIDTH * WF_HEIGHT);
#endif
    endWrite();
  }

protected:
  void tftInit(void) override
  {
    pinMode(WF_PIN_LCD_RST, OUTPUT);
    digitalWrite(WF_PIN_LCD_CS, LOW);
    delay(50);
    digitalWrite(WF_PIN_LCD_RST, LOW);
    delay(50);
    digitalWrite(WF_PIN_LCD_RST, HIGH);
    delay(50);
    _bus->batchOperation(WAVESHARE_ST7789_INIT, sizeof(WAVESHARE_ST7789_INIT));
  }
};

static FbCanvas gCanvas(gFrame);
static Scene gScene;
static WaveshareST7789 *gDisplay = nullptr;
static uint32_t gLastFrame = 0;

void wf_setup(void)
{
  Serial.begin(115200);
  delay(200);
  Serial.println(F("Winter Fireworks - ESP32-C6-LCD-1.3"));

  wfSeedRandom();

  Arduino_DataBus *bus = new Arduino_ESP32SPI(
      WF_PIN_LCD_DC, WF_PIN_LCD_CS, WF_PIN_SCLK,
      WF_PIN_MOSI, WF_PIN_MISO);
  gDisplay = new WaveshareST7789(bus, WF_PIN_LCD_RST, 0, true,
                                 WF_WIDTH, WF_HEIGHT);
  if (!gDisplay->begin(WF_SPI_FREQ))
    Serial.println(F("ERROR: ST7789 init failed"));

  // Backlight: same API and 1 kHz / 10-bit settings as the Waveshare demo.
  ledcAttach(WF_PIN_BL, 1000, 10);
  ledcWrite(WF_PIN_BL, BACKLIGHT_BRIGHTNESS * 10);

  gScene.init(wfMillis());
  gScene.draw(gCanvas, wfMillis());
  gDisplay->flush(gFrame);
  gLastFrame = wfMillis();
  Serial.println(F("Ready. 'S' = finale, 'M' = giant golden waterfall."));
}

void wf_loop(void)
{
  if (Serial.available())
  {
    int cmd = Serial.read();
    if (cmd == 'S') gScene.triggerSpecial(wfMillis());
    else if (cmd == 'M' || cmd == 'm') gScene.triggerMega(wfMillis());
  }

  uint32_t now = wfMillis();
  uint32_t period = 1000u / TARGET_FPS;
  if ((int32_t)(now - gLastFrame) >= (int32_t)period)
  {
    gLastFrame = now;
    gScene.update(now);
    gScene.draw(gCanvas, now);
    gDisplay->flush(gFrame);
  }
  else
    delay(1);   // yield only; animation timing never depends on delay()
}
