#pragma once

#include "display_config.h"
#include "wf_canvas.h"
#include "wf_platform.h"

enum WfFireworkType
{
  FW_CHRYS = 0,   // golden chrysanthemum - full glowing disc
  FW_PEONY = 1,   // colourful peony - full disc
  FW_WILLOW = 2,  // silver weeping willow - long drooping streaks
  FW_STAR  = 3,   // green+white short radial starburst filler
  FW_RING  = 4,   // expanding halo ring
  FW_HEART = 5,   // red/pink heart that BLOOMS outward from the burst centre
  FW_PALM  = 6,   // upward palm / fountain with drooping tips
  FW_SPIRAL= 7,   // golden-white glowing spiral that BLOOMS outward
  FW_MEGA  = 8,   // rare giant golden waterfall launched from lower-middle
  // Point-cloud outline shapes (bloom out, hold, then fall & fade).
  FW_SHAPE_PLANE  = 9,
  FW_SHAPE_FLOWER = 10,
  FW_SHAPE_SMILE  = 11,
  FW_SHAPE_JELLY  = 12,
  FW_SHAPE_STAR   = 13,
  FW_SHAPE_KUN    = 14,
  FW_SHAPE_CRAB   = 15
};
#define FW_SHAPE_FIRST FW_SHAPE_PLANE
#define FW_SHAPE_LAST  FW_SHAPE_CRAB

enum WfParticleKind
{
  PK_NORMAL = 0,
  PK_EMBER  = 1,
  PK_WILLOW = 2,   // long-trail spark (willow / palm / mega)
  PK_BLOOM  = 3,   // outline spark that eases out to a target then holds
  PK_SHAPE  = 4    // point-cloud shape spark: bloom -> hold -> fall & fade
};

struct WfRocket
{
  bool active;
  int16_t x, y, vy;
  uint8_t targetY, type, palette;
  int16_t tx[WF_ROCKET_TRAIL_LEN], ty[WF_ROCKET_TRAIL_LEN];
  uint8_t head;
};

struct WfParticle
{
  bool active;
  int32_t x, y;       // Q7 fixed-point pixel coordinates (x * 128)
  int16_t vx, vy;     // Q7 pixel/tick
  int8_t gravity;     // Q8
  uint8_t life, maxLife;
  uint8_t r, g, b;
  uint8_t kind, phase;

  // For PK_BLOOM sparks: target offset (in whole pixels) from burst centre.
  // While bloomTicks > 0 the spark eases from the centre to (bx+ox, by+oy).
  int16_t bx, by;     // burst centre, whole pixels
  int16_t ox, oy;     // target offset, whole pixels
  uint8_t bloomTicks; // remaining easing frames (0 = arrived)
  uint8_t holdTicks;  // PK_SHAPE: hold frames before the fall begins
  int16_t driftX;     // PK_SHAPE: gentle horizontal sway during the fall
  bool lush;          // spherical bursts: brighter core, longer trail, more halo
};

struct WfPendingBurst
{
  bool active;
  uint32_t at;
  int16_t x, y;
  uint8_t type, palette;
};

class Fireworks
{
public:
  void init(uint32_t now);
  void update(uint32_t now);
  void draw(WfCanvas &c, uint32_t now) const;

  /* Public so the preview (and the serial command 'S') can force a finale. */
  void triggerSpecial(uint32_t now);
  /* Force a giant golden waterfall (serial 'M' / preview button). */
  void triggerMega(uint32_t now);
  bool isSpecial(void) const { return special; }
  int  activeParticles(void) const { return particleCount; }

private:
  void launch(int x, int targetY, uint8_t type, uint8_t palette);
  void explode(int x, int y, uint8_t type, uint8_t palette, bool specialBurst);
  void scheduleStarburst(uint32_t at, int x, int y, uint8_t palette);
  int  freeParticle(bool specialBurst) const;
  int  liveRockets(void) const;
  bool megaInFlight(void) const;
  void specialUpdate(uint32_t now);

  WfRocket rocket[MAX_FIREWORKS];
  WfParticle particle[MAX_PARTICLES];
  WfPendingBurst pending[WF_PENDING_BURSTS];

  uint16_t particleCount;
  uint32_t nextLaunch;
  uint32_t nextSpecial;
  uint32_t nextMega;
  uint32_t megaWaitStart; // >0 while waiting for the pool to drain before mega
  uint32_t nextShape;   // independent cadence for point-cloud shape fireworks
  uint32_t specialStart;
  bool special;
  uint8_t specialStep;
};
