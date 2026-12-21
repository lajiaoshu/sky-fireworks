#include "fireworks.h"
#include "shape_data.h"

// Four RGB triplets per palette: gold, vivid, silver, warm mix, champagne.
static const uint8_t PALETTE[5][12] = {
  {255,205, 90,  255,242,190,  255,165, 60,  246,225,150},
  {255, 92,120,  255,164,192,  110,150,255,  190,120,255},
  {226,238,255,  255,226,165,  188,212,242,  255,248,224},
  {255,110, 90,  255,205,120,  255, 96,180,  130,170,255},
  {255,232,145,  255,255,222,  255,192,100,  220,240,255}
};

// Colours for the Sky-Children-style special shapes.
static const uint8_t C_ROSE[3]   = {255,  92, 130};
static const uint8_t C_PINK[3]   = {255, 150, 185};
static const uint8_t C_WARMW[3]  = {255, 232, 220};
static const uint8_t C_GOLD[3]   = {255, 214, 120};
static const uint8_t C_IVORY[3]  = {255, 250, 232};
static const uint8_t C_GREEN[3]  = {170, 245, 130};
static const uint8_t C_WHITE[3]  = {240, 255, 242};

// Random glow colours for the point-cloud shapes. Each burst picks one at
// random, so the same shape can appear in a different colour every time.
static const uint8_t SHAPE_GLOW[10][3] = {
  {255,  92, 122},  // rose
  {255, 176,  58},  // amber
  {255, 225,  74},  // gold
  {110, 240, 160},  // mint
  { 79, 216, 255},  // cyan
  {138, 123, 255},  // violet
  {255, 123, 224},  // pink
  {255, 138,  58},  // orange
  {125, 255, 212},  // aqua
  {240, 255, 242}   // white
};

static const uint16_t SPECIAL_STEP_MS[WF_SPECIAL_STEPS] = {
  0, 1500, 3000, 4500, 6000, 8200
};

static inline bool skyPixel(int x, int y)
{
  return x >= 0 && x < WF_WIDTH && y >= 0 && y <= WF_FIREWORKS_MAX_Y;
}

static inline bool rocketPixel(int x, int y)
{
  return x >= 0 && x < WF_WIDTH && y >= 0 && y < WF_HEIGHT;
}

void Fireworks::init(uint32_t now)
{
  for (int i = 0; i < MAX_FIREWORKS; ++i) rocket[i].active = false;
  for (int i = 0; i < MAX_PARTICLES; ++i) particle[i].active = false;
  for (int i = 0; i < WF_PENDING_BURSTS; ++i) pending[i].active = false;
  particleCount = 0;
  nextLaunch = now + 600;
  nextSpecial = now + (uint32_t)wfRand(28000, 48000);
  nextMega    = now + (uint32_t)wfRand(36000, 62000);
  megaWaitStart = 0;
  nextShape   = now + (uint32_t)wfRand(1800, 3200);
  specialStart = 0;
  special = false;
  specialStep = 0;
}

int Fireworks::liveRockets(void) const
{
  int n = 0;
  for (int i = 0; i < MAX_FIREWORKS; ++i) if (rocket[i].active) ++n;
  return n;
}

bool Fireworks::megaInFlight(void) const
{
  for (int i = 0; i < MAX_FIREWORKS; ++i)
    if (rocket[i].active && rocket[i].type == FW_MEGA) return true;
  return false;
}

int Fireworks::freeParticle(bool specialBurst) const
{
  int limit = specialBurst ? MAX_PARTICLES : NORMAL_PARTICLE_CAP;
  for (int i = 0; i < limit; ++i)
    if (!particle[i].active) return i;
  return -1;
}

void Fireworks::launch(int x, int targetY, uint8_t type, uint8_t palette)
{
  for (int i = 0; i < MAX_FIREWORKS; ++i)
  {
    if (rocket[i].active) continue;
    WfRocket &r = rocket[i];
    r.active = true;
    r.x = (int16_t)x;
    r.y = WF_HEIGHT - 6;
    r.vy = (int16_t)(-wfRand(700, 900));    // ~2.7..3.5 px per tick
    r.targetY = (uint8_t)targetY;
    r.type = type;
    r.palette = palette;
    r.head = 0;
    for (int k = 0; k < WF_ROCKET_TRAIL_LEN; ++k)
    {
      r.tx[k] = (int16_t)x;
      r.ty[k] = WF_HEIGHT - 6;
    }
    return;
  }
}

void Fireworks::scheduleStarburst(uint32_t at, int x, int y, uint8_t palette)
{
  for (int i = 0; i < WF_PENDING_BURSTS; ++i)
  {
    if (pending[i].active) continue;
    pending[i].active = true;
    pending[i].at = at;
    pending[i].x = (int16_t)wfClamp(x, 30, 210);
    pending[i].y = (int16_t)wfClamp(y, 22, 130);
    pending[i].type = FW_STAR;
    pending[i].palette = palette;
    return;
  }
}

void Fireworks::explode(int x, int y, uint8_t type, uint8_t palette,
                        bool specialBurst)
{
  // ---- Point-cloud outline shapes ---------------------------------------
  // Fixed dot patterns (plane / flower / smile / jellyfish / star / kun /
  // crab). Particles bloom from the burst centre to their target offset,
  // hold briefly, then drift down and fade like falling embers.
  if (type >= FW_SHAPE_FIRST && type <= FW_SHAPE_LAST)
  {
    const WfShape &sh = WF_SHAPES[type - FW_SHAPE_FIRST];
    const uint8_t *glow = SHAPE_GLOW[wfRand(0, 9)];   // random colour per burst
uint8_t ci = (uint8_t)(type - FW_SHAPE_FIRST);
for (uint8_t i = 0; i < sh.n; ++i)
{
// Use the full pool so a shape is never truncated to a half-outline
// when ordinary fireworks happen to occupy the normal-cap slots.
int idx = freeParticle(true);
if (idx < 0) break;
      WfParticle &p = particle[idx];
      p.active = true;
      p.lush = false;
      p.bx = (int16_t)x;
      p.by = (int16_t)y;
      p.ox = sh.pts[i * 2];
      p.oy = sh.pts[i * 2 + 1];
      p.x = (int32_t)(x << 7);
      p.y = (int32_t)(y << 7);
      p.vx = 0;
      p.vy = 0;
      p.gravity = 0;
      p.bloomTicks = WF_UNFOLD_TICKS;
      p.holdTicks = (uint8_t)wfRand(34, 52);          // hold ~1.7-2.6 s at 20fps
      p.driftX = (int16_t)wfRand(-9, 9);              // gentle sideways sway
      p.life = p.maxLife = (uint8_t)wfRand(150, 205); // total on-screen time
      p.phase = (uint8_t)wfRand(0, 255);
      p.kind = PK_SHAPE;
      // A few sparks in every shape are tinted toward white for depth.
      if ((i % 9) == 0)
      {
        p.r = (uint8_t)((glow[0] + 255) / 2);
        p.g = (uint8_t)((glow[1] + 255) / 2);
        p.b = (uint8_t)((glow[2] + 255) / 2);
      }
      else
      {
        p.r = glow[0]; p.g = glow[1]; p.b = glow[2];
      }
      ++particleCount;
    }
    (void)ci;
    return;
  }

  int n, speedMin, speedMax, gravity, lifeMin, lifeMax;
  switch (type)
  {
  case FW_CHRYS:
    n = wfRand(96, 120); speedMin = 205; speedMax = 372;
    gravity = 5; lifeMin = 62; lifeMax = 92; break;
  case FW_PEONY:
    n = wfRand(88, 110); speedMin = 185; speedMax = 345;
    gravity = 7; lifeMin = 50; lifeMax = 76; break;
  case FW_WILLOW:
    n = wfRand(58, 76); speedMin = 130; speedMax = 240;
    gravity = 3; lifeMin = 96; lifeMax = 138; break;
  case FW_RING:
    n = wfRand(76, 96); speedMin = 250; speedMax = 288;
    gravity = 2; lifeMin = 52; lifeMax = 72; break;
  case FW_HEART:
    n = wfRand(58, 72); speedMin = 0; speedMax = 0;
    gravity = 0; lifeMin = 96; lifeMax = 128; break;
  case FW_SPIRAL:
    n = wfRand(64, 80); speedMin = 0; speedMax = 0;
    gravity = 0; lifeMin = 92; lifeMax = 124; break;
  case FW_PALM:
    n = wfRand(44, 58); speedMin = 155; speedMax = 255;
    gravity = 6; lifeMin = 68; lifeMax = 102; break;
  case FW_MEGA:
    n = WF_MEGA_PARTICLES; speedMin = 120; speedMax = 340;
    gravity = 4; lifeMin = 118; lifeMax = 188; break;
  default: // FW_STAR - green + white short radial
    n = wfRand(12, 20); speedMin = 165; speedMax = 255;
    gravity = 4; lifeMin = 34; lifeMax = 50; break;
  }
  if (specialBurst && type != FW_MEGA) n = n * 85 / 100;  // reserve budget

  bool bloom = (type == FW_HEART || type == FW_SPIRAL);
  const uint8_t dirs = (type == FW_STAR) ? (uint8_t)(wfRand(0, 1) ? 6 : 8) : 0;
  uint8_t basePhase = (uint8_t)wfRand(0, 63);

  // How many particles can we actually allocate?  If the pool is busy and we
  // only get part of the burst, the phase must still span the FULL circle.
  // Previously phase = i*64/n with a plain 0..n-1 loop: running out of slots
  // mid-loop kept only the low-i particles = phase 0..31 = vx>=0 = RIGHT HALF
  // ONLY.  That produced a half ring/disc in the middle of an empty screen.
  // Fix: (1) interleave the phase order so early particles already cover all
  // quadrants, and (2) divide by the ACTUAL allocated count, not the nominal n.
  bool useFullPool = (type == FW_MEGA || specialBurst);
  int poolLimit = useFullPool ? MAX_PARTICLES : NORMAL_PARTICLE_CAP;
  int avail = 0;
  for (int k = 0; k < poolLimit; ++k) if (!particle[k].active) ++avail;
  int gen = (n < avail) ? n : avail;                 // actual burst size
  if (gen <= 0) return;

  for (int i = 0; i < gen; ++i)
  {
    int idx = freeParticle(useFullPool);
    if (idx < 0) break;
    WfParticle &p = particle[idx];

    // Divide by gen (the ACTUAL allocated count), not nominal n. Even if the
    // pool was busy and we could only spawn part of the burst, those sparks
    // still span the full 0..63 phase range => a complete circle, not a half.
    uint8_t phase;
    if (dirs)
      phase = (uint8_t)(i * 64 / gen * (8 / dirs) + basePhase);
    else if (type == FW_RING)
      phase = (uint8_t)(i * 64 / gen + wfRand(0, 1));  // near-uniform radius
    else if (type == FW_PALM)
      phase = (uint8_t)(wfRand(0, 14) + 57) & 63;      // upward fan, phase 0 = up
    else
      phase = (uint8_t)(i * 64 / gen + wfRand(0, 3));

    int u = wfRand(0, 999);
    int sp;
    if (type == FW_RING)
      sp = speedMin + (speedMax - speedMin) * u / 999;   // tight radial band
    else
    {
      // Bias toward low speed: bright core, full mid-disc, sparse fast sparks.
      int floorSp = speedMin * 32 / 100;
      sp = floorSp + ((speedMax - floorSp) * u * u) / (999 * 999);
    }

    // Edge-safe scaling ----------------------------------------------------
    // A radial burst detonating near a panel edge must shrink its radius so
    // the WHOLE ring/disc stays on screen. Previously a ring bursting at
    // x=194 lost its right half, and one at y=30 lost its top - sparks were
    // silently dropped by skyPixel(). Because the four directions rotate the
    // framebuffer, "screen right" maps to source x-high in direction 1 but to
    // source y-low in direction 2, so BOTH axes must be constrained (a
    // one-axis fix still clips in the other directions).
    // Mega is excluded: it launches from the centre and its full-width
    // cascade is intentional. Bloom/shape types use fixed offsets and don't
    // consume sp here, so this is harmless for them.
    if (type != FW_MEGA)
    {
      int margin = x;                                   // left edge
      int mx = WF_WIDTH - 1 - x;      if (mx < margin) margin = mx;  // right
      int my = y;                     if (my < margin) margin = my;  // top
      int mb = WF_FIREWORKS_MAX_Y - y; if (mb < margin) margin = mb; // bottom
      margin -= 4;                                      // trail/halo safety
      if (margin < 16) margin = 16;
      int maxSp = margin * 128 / lifeMax;               // conservative: use max life
      if (sp > maxSp) sp = maxSp;
    }

    int vx = wfSin(phase) * sp / 127;
    int vy = -wfSin(phase + 16) * sp / 127;
    if (type == FW_WILLOW)
    {
      vy = vy * 3 / 4 - sp / 5;             // long, graceful downward fall
      vx = vx * 85 / 100;
    }
    else if (type == FW_PALM)
    {
      vy -= sp / 6;                         // stronger initial lift
      vx = vx * 70 / 100;                   // narrow fountain
    }
    else if (type == FW_MEGA)
    {
      vy -= sp / 3;                         // strong lift -> huge dome, then falls
      vx = vx * 105 / 100;
    }

    p.active = true;
    p.maxLife = (uint8_t)wfRand(lifeMin, lifeMax);
    p.life = p.maxLife;
    p.kind = PK_NORMAL;
    p.phase = (uint8_t)wfRand(0, 255);
    p.bloomTicks = 0;
    p.lush = (type == FW_CHRYS || type == FW_PEONY || type == FW_RING);

    if (bloom)
    {
      // Start every spark at the burst centre; ease it out to a target that
      // traces the outline. This is what makes the shape "bloom" outward
      // instead of appearing all at once.
      int hx = 0, hy = 0;
      if (type == FW_HEART)
      {
        // Heart outline: x = 16 sin^3 t,
        // y = -(13 cos t - 5 cos2t - 2cos3t - cos4t), scaled to ~60x42 px.
        int st = wfSin(phase), ct = wfSin(phase + 16);
        int c2 = wfSin(phase * 2 + 16);
        int c3 = wfSin(phase * 3 + 16);
        int c4 = wfSin(phase * 4 + 16);
        hx = 30 * st * st * st / (127 * 127 * 127);
        hy = -(19 * ct - 7 * c2 - 3 * c3 - c4) / 127;
      }
      else // FW_SPIRAL: Archimedean spiral, unfurls from the centre.
      {
        int ang = i * 128 / gen;            // two turns across the particle set
        int rad = 4 + (i * 42 / gen);       // grows from 4 to 46 px
        hx = wfSin(ang) * rad / 127;
        hy = -wfSin(ang + 16) * rad / 127;
      }
      p.bx = (int16_t)x;
      p.by = (int16_t)y;
      p.ox = (int16_t)hx;
      p.oy = (int16_t)hy;
      p.x = (int32_t)(x << 7);
      p.y = (int32_t)(y << 7);
      p.vx = 0;
      p.vy = 0;
      p.gravity = 0;
      p.bloomTicks = WF_UNFOLD_TICKS;
      p.kind = PK_BLOOM;
    }
    else
    {
      p.x = (int32_t)(x << 7);
      p.y = (int32_t)(y << 7);
      p.vx = (int16_t)vx;
      p.vy = (int16_t)vy;
      p.gravity = (int8_t)gravity;
    }

    // Colour ---------------------------------------------------------------
    const uint8_t *col = 0;
    if (type == FW_HEART)
      col = (i % 3 == 0) ? C_WARMW : ((i % 2) ? C_PINK : C_ROSE);
    else if (type == FW_SPIRAL)
      col = (i % 4 == 0) ? C_IVORY : C_GOLD;
    else if (type == FW_STAR)
      col = (i % 2) ? C_WHITE : C_GREEN;
  else if (type == FW_MEGA)
    col = (i % 7 == 0) ? C_IVORY : ((i % 3) ? C_GOLD : C_WARMW);
    else
    {
      uint8_t ci;
      if (type == FW_CHRYS)      ci = (wfRand(0, 9) < 7) ? (uint8_t)wfRand(0, 1) : 3;
      else if (type == FW_WILLOW)ci = (wfRand(0, 9) < 6) ? 0 : 2;
      else if (type == FW_RING)  ci = (wfRand(0, 9) < 5) ? 4 : 0;
      else if (type == FW_PALM)  ci = (wfRand(0, 9) < 6) ? 0 : 3;
      else                       ci = (uint8_t)(i % 4);
      p.r = PALETTE[palette][ci * 3];
      p.g = PALETTE[palette][ci * 3 + 1];
      p.b = PALETTE[palette][ci * 3 + 2];
      col = 0;
    }
    if (col)
    {
      p.r = col[0];
      p.g = col[1];
      p.b = col[2];
    }

    if (type == FW_CHRYS && wfRand(0, 99) < 12)
    {
      p.kind = PK_EMBER;
      p.life = p.maxLife = (uint8_t)wfRand(95, 145);
    }
    else if ((type == FW_WILLOW || type == FW_PALM || type == FW_MEGA) &&
             p.kind != PK_BLOOM)
      p.kind = PK_WILLOW;
    ++particleCount;
  }

  // Occasional secondary sparkle in ordinary shows.
  if (!specialBurst && type != FW_STAR && type != FW_MEGA && wfRand(0, 99) < 24)
  {
    scheduleStarburst(wfMillis() + (uint32_t)wfRand(190, 460),
                      x + wfRand(-16, 16), y + wfRand(-12, 12),
                      (uint8_t)wfRand(0, 4));
  }
}

void Fireworks::triggerSpecial(uint32_t now)
{
  special = true;
  specialStep = 0;
  specialStart = now;
  for (int i = 0; i < WF_PENDING_BURSTS; ++i) pending[i].active = false;
}

void Fireworks::triggerMega(uint32_t now)
{
  // The caller has already let the previous show fade out naturally, so only
  // a few embers remain here. Clear them so the waterfall owns the whole pool.
  for (int i = 0; i < MAX_PARTICLES; ++i) particle[i].active = false;
  for (int i = 0; i < MAX_FIREWORKS; ++i) rocket[i].active = false;
  for (int i = 0; i < WF_PENDING_BURSTS; ++i) pending[i].active = false;
  particleCount = 0;
  special = false;
  megaWaitStart = 0;
  launch(wfRand(96, 144), (uint8_t)wfRand(70, 100), FW_MEGA, 0);
  nextMega = now + (uint32_t)wfRand(60000, 100000);
  nextLaunch = now + 5200;
}

void Fireworks::specialUpdate(uint32_t now)
{
  while (specialStep < WF_SPECIAL_STEPS &&
         (int32_t)(now - specialStart - SPECIAL_STEP_MS[specialStep]) >= 0)
  {
    switch (specialStep)
    {
    case 0:
      launch(52, 56, FW_CHRYS, 0);
      launch(120, 42, FW_RING, 0);
      launch(188, 60, FW_PEONY, 1);
      break;
    case 1:
      launch(40, 50, FW_HEART, 3);
      launch(200, 48, FW_PALM, 0);
      break;
    case 2:
      scheduleStarburst(now + 80,  52, 56, 0);
      scheduleStarburst(now + 220, 104, 40, 4);
      scheduleStarburst(now + 360, 152, 62, 1);
      scheduleStarburst(now + 500, 196, 46, 0);
      break;
    case 3:
      launch(78, 44, FW_WILLOW, 2);
      launch(164, 52, FW_RING, 4);
      break;
    case 4:
      launch(118, 56, FW_HEART, 1);
      scheduleStarburst(now + 200, 40, 82, 4);
      scheduleStarburst(now + 380, 202, 84, 0);
      break;
    default:
      special = false;
      nextSpecial = now + (uint32_t)wfRand(72000, 128000);
      nextLaunch = now + 1600;
      break;
    }
    ++specialStep;
  }
}

void Fireworks::update(uint32_t now)
{
  if (special) specialUpdate(now);

  // Rare giant waterfall. When due, do NOT wipe the screen instantly.
  // Enter a "drain" phase: hold off all new launches so the current
  // particles fade out on their own, then clear the last few embers and
  // launch the cascade. This makes the transition look natural.
  if (megaWaitStart == 0 && !special && !megaInFlight() &&
      (int32_t)(now - nextMega) >= 0)
  {
    megaWaitStart = now;                       // begin natural drain
  }
  if (megaWaitStart != 0)
  {
    bool drained = (particleCount < 8);
    bool gaveUp  = (int32_t)(now - megaWaitStart) > 14000;  // safety cap
    if (drained || gaveUp)
    {
      triggerMega(now);                        // clears remaining embers + launches
      megaWaitStart = 0;
    }
  }
  bool draining = (megaWaitStart != 0);        // suppress new bursts while draining

  if (!draining && !special && !megaInFlight() && (int32_t)(now - nextLaunch) >= 0)
  {
    if (liveRockets() < 2 && particleCount < NORMAL_PARTICLE_CAP - 45)
    {
      int r = wfRand(0, 99);
      uint8_t type;
      if      (r < 18) type = FW_CHRYS;
      else if (r < 34) type = FW_PEONY;
      else if (r < 46) type = FW_WILLOW;
      else if (r < 58) type = FW_RING;
      else if (r < 70) type = FW_HEART;
      else if (r < 84) type = FW_PALM;
      else             type = FW_STAR;

      uint8_t palette;
      if (type == FW_CHRYS || type == FW_PALM) palette = (uint8_t)(wfRand(0, 1) ? 0 : 4);
      else if (type == FW_WILLOW)              palette = 2;
      else                                     palette = (uint8_t)wfRand(0, 4);

      launch(wfRand(46, 194), wfRand(30, 112), type, palette);
      nextLaunch = now + (uint32_t)wfRand(1000, 2350);

      if (wfRand(0, 99) < 28 && liveRockets() < 2)
      {
        launch(wfRand(46, 194), wfRand(36, 104),
               (uint8_t)wfRand(0, 7), (uint8_t)wfRand(0, 4));
      }
      if (wfRand(0, 99) < 24 && particleCount < 110)
        scheduleStarburst(now + (uint32_t)wfRand(400, 1100),
                          wfRand(38, 202), wfRand(36, 118),
                          (uint8_t)wfRand(0, 4));
    }
    else
      nextLaunch = now + 420;
  }

  // NOTE: the mega launch is handled exclusively by the drain phase above.
  // Do not add a second "now >= nextMega -> triggerMega()" here: it would
  // fire in the same frame the drain starts and bypass the whole fade-out.

  // Point-cloud outline shapes: own cadence, independent of the nine classic
  // types so the original show is untouched. One shape every 2.5-4.5 s.
  if (!draining && !special && !megaInFlight() && (int32_t)(now - nextShape) >= 0)
  {
    if (liveRockets() < 2 && particleCount < NORMAL_PARTICLE_CAP - 45)
    {
      uint8_t st = (uint8_t)(FW_SHAPE_FIRST + wfRand(0, 6));
      launch(wfRand(64, 176), (uint8_t)wfRand(46, 118), st, 0);
      nextShape = now + (uint32_t)wfRand(2500, 4500);
    }
    else
      nextShape = now + 700;
  }

  if (!draining && !special && (int32_t)(now - nextSpecial) >= 0)
  {
    if (wfRand(0, 99) < 55)
      triggerSpecial(now);
    else
      nextSpecial = now + (uint32_t)wfRand(30000, 62000);
  }

  for (int i = 0; i < WF_PENDING_BURSTS; ++i)
  {
    WfPendingBurst &b = pending[i];
    if (b.active && (int32_t)(now - b.at) >= 0)
    {
      b.active = false;
      explode(b.x, b.y, b.type, b.palette, special);
    }
  }

  for (int i = 0; i < MAX_FIREWORKS; ++i)
  {
    WfRocket &r = rocket[i];
    if (!r.active) continue;
    for (int k = WF_ROCKET_TRAIL_LEN - 1; k > 0; --k)
    {
      r.tx[k] = r.tx[k - 1];
      r.ty[k] = r.ty[k - 1];
    }
    r.tx[0] = r.x;
    r.ty[0] = r.y;
    r.y += (int16_t)(r.vy >> 8);
    r.vy += 2;   // slight slowdown near the top
    if (r.y <= r.targetY)
    {
      r.active = false;
      explode(r.x, r.y, r.type, r.palette, special || r.type == FW_MEGA);
    }
  }

  for (int i = 0; i < MAX_PARTICLES; ++i)
  {
    WfParticle &p = particle[i];
    if (!p.active) continue;

    if ((p.kind == PK_BLOOM || p.kind == PK_SHAPE) && p.bloomTicks > 0)
    {
      int prevX = p.x, prevY = p.y;
      --p.bloomTicks;
      int t = WF_UNFOLD_TICKS - p.bloomTicks;      // 1..N
      int tq = t * 255 / WF_UNFOLD_TICKS;          // 0..255
      int inv = 255 - tq;
      int e = 255 - (inv * inv) / 255;             // quadratic ease-out
      p.x = (int32_t)(((int32_t)p.bx * 255 + (int32_t)p.ox * e) / 255) << 7;
      p.y = (int32_t)(((int32_t)p.by * 255 + (int32_t)p.oy * e) / 255) << 7;
      p.vx = (int16_t)wfClamp((int)(p.x - prevX), -2400, 2400);
      p.vy = (int16_t)wfClamp((int)(p.y - prevY), -2400, 2400);
      if (p.bloomTicks == 0)
      {
        if (p.kind == PK_SHAPE)
        {
          // Shape arrived: hold position, then it will fall in the else path.
          p.vx = 0; p.vy = 0;
        }
        else
        {
          // Arrived: gentle upward drift, no longer following the ease curve.
          p.vx = (int16_t)wfRand(-5, 5);
          p.vy = (int16_t)wfRand(-9, -2);
        }
      }
    }
    else if (p.kind == PK_SHAPE)
    {
      // Shape outline: hold briefly at the target, then fall & fade like
      // petals / embers (gently swaying sideways, accelerating downward).
      if (p.holdTicks > 0)
      {
        --p.holdTicks;
      }
      else
      {
        p.vy += 6;                                   // slow gravity, Q8-ish
        if (p.vy > 640) p.vy = 640;                  // cap fall speed
        int sway = (int)(wfSin((int)(now / 90u) + p.phase) * 26 / 127);
        p.vx = (int16_t)(p.driftX + sway);
        p.x += p.vx;
        p.y += p.vy;
      }
    }
    else
    {
      p.vy += p.gravity;
      p.x += p.vx;      // everything stays in Q7; only drawing truncates
      p.y += p.vy;
    }

    if (--p.life == 0)
    {
      p.active = false;
      --particleCount;
    }
  }
}

void Fireworks::draw(WfCanvas &c, uint32_t now) const
{
  // Rocket heads + warm trails.
  for (int i = 0; i < MAX_FIREWORKS; ++i)
  {
    const WfRocket &r = rocket[i];
    if (!r.active) continue;
    for (int k = 1; k < WF_ROCKET_TRAIL_LEN; ++k)
    {
      int tx = r.tx[k], ty = r.ty[k];
      if (!rocketPixel(tx, ty)) continue;
      c.setPixel(tx, ty, wfScale(WF_ROCKET_WARM, (uint8_t)(235 - k * 22)));
    }
    if (rocketPixel(r.x, r.y))
    {
      c.setPixel(r.x, r.y, WF_SPARK_WHITE);
      c.setPixel(r.x, r.y + 1, wfScale(WF_ROCKET_WARM, 210));
      c.setPixel(r.x + 1, r.y, wfScale(WF_ROCKET_WARM, 190));
    }
  }

  // Burst particles. Each spark leaves a short streak sampled backwards along
  // its velocity vector: Q7 velocity is the displacement of one tick, so the
  // position k ticks ago is (x - vx*k) >> 7. Bloom sparks set vx/vy to their
  // per-frame ease displacement, so their outward motion leaves a streak too.
  for (int i = 0; i < MAX_PARTICLES; ++i)
  {
    const WfParticle &p = particle[i];
    if (!p.active) continue;
    int px = p.x >> 7, py = p.y >> 7;
    if (!skyPixel(px, py)) continue;

    uint16_t b = (uint8_t)((int)p.life * 255 / p.maxLife);
    if (b < 22) continue;             // never leave dark specks in the sky
    if (p.kind == PK_EMBER)
      b = ((now / 95u + p.phase) & 3) ? (uint8_t)(b * 55 / 100) : 255;
    uint16_t col = wfScale(wfRGB(p.r, p.g, p.b), (uint8_t)b);

    int steps = (p.kind == PK_WILLOW) ? 5
              : (p.kind == PK_BLOOM)  ? 2
              : (p.kind == PK_SHAPE)  ? 2
              : (p.kind == PK_EMBER)  ? 2
              : p.lush                ? 4 : WF_PARTICLE_TRAIL;
    for (int k = steps; k >= 1; --k)
    {
      int tx = (int)((p.x - (int32_t)p.vx * k) >> 7);
      int ty = (int)((p.y - (int32_t)p.vy * k) >> 7);
      if (!skyPixel(tx, ty)) continue;
      int fade = 92 - ((k - 1) * 62 / (steps > 1 ? steps - 1 : 1));
      c.setPixel(tx, ty, wfScale(col, (uint8_t)fade));
    }

    // A little halo on a few sparks only - keeps the black sky deep.
    // Outline sparks get more halo so the heart / spiral read as glowing lines.
    // Lush spherical bursts get roughly a third of sparks glowing for a
    // denser, more brilliant sphere.
    bool halo = (p.kind == PK_BLOOM || p.kind == PK_SHAPE) ? ((p.phase & 1) == 0)
              : p.lush                                      ? ((p.phase & 1) == 0)
                                                           : ((p.phase & 7) == 0);
    if (halo)
    {
      uint16_t hc = wfScale(col, (uint8_t)((p.kind == PK_BLOOM || p.kind == PK_SHAPE) ? 95
                                          : p.lush ? 82 : 65));
      if (skyPixel(px - 1, py)) c.setPixel(px - 1, py, hc);
      if (skyPixel(px + 1, py)) c.setPixel(px + 1, py, hc);
      if (skyPixel(px, py - 1)) c.setPixel(px, py - 1, hc);
      if (skyPixel(px, py + 1)) c.setPixel(px, py + 1, hc);
    }
    c.setPixel(px, py, col);
  }
}
