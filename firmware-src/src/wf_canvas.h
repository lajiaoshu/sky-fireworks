#pragma once

#include "display_config.h"

/*
 * Minimal drawing surface shared by the firmware and the desktop preview.
 * No Arduino types here - the same algorithms can be compiled anywhere.
 */
class WfCanvas
{
public:
  virtual ~WfCanvas() {}

  virtual void setPixel(int x, int y, uint16_t color) = 0;
  virtual void hLine(int x, int y, int w, uint16_t color) = 0;
  virtual void fillRect(int x, int y, int w, int h, uint16_t color) = 0;
  virtual void fillCircle(int cx, int cy, int r, uint16_t color) = 0;
  virtual void line(int x0, int y0, int x1, int y1, uint16_t color) = 0;

  void vLine(int x, int y, int h, uint16_t color)
  {
    while (h-- > 0) setPixel(x, y++, color);
  }

  void frameRect(int x, int y, int w, int h, uint16_t color)
  {
    hLine(x, y, w, color);
    hLine(x, y + h - 1, w, color);
    vLine(x, y, h, color);
    vLine(x + w - 1, y, h, color);
  }
};
