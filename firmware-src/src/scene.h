#pragma once

#include "environment.h"
#include "fireworks.h"

/* Composition root: identical order on the device and in the preview. */
class Scene
{
public:
  void init(uint32_t now);
  void update(uint32_t now);
  void draw(WfCanvas &c, uint32_t now) const;
  void triggerSpecial(uint32_t now) { fireworks.triggerSpecial(now); }
  void triggerMega(uint32_t now) { fireworks.triggerMega(now); }
  bool isSpecial(void) const { return fireworks.isSpecial(); }

  Environment env;
  Fireworks fireworks;
};
