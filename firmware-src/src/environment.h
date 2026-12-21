#pragma once

#include "display_config.h"
#include "wf_canvas.h"
#include "wf_platform.h"

struct WfStar
{
  uint8_t x, y;
  uint8_t phase;
  uint8_t tier;       // 0 = faint, 1 = medium, 2 = bright with cross flare
};

/* A meteor with a full life: appears dim at a random spot, brightens, streaks
 * across the sky in a random direction, then fades out. */
struct WfMeteor
{
  bool active;
  int32_t x, y;       // Q7 fixed point
  int16_t vx, vy;     // Q7 per tick
  uint8_t life, maxLife;
  uint8_t peak;       // peak brightness 110..255
  uint8_t tail;       // trail length in samples
};

/* Pure black night sky, a dense dim star field and the occasional meteor. */
class Environment
{
public:
  void init(void);
  void update(uint32_t now);
  void drawBackground(WfCanvas &c, uint32_t now) const;

private:
  WfStar star[MAX_STARS];
  WfMeteor meteor;
  uint32_t meteorNext;
};
