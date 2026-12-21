#include "environment.h"

void Environment::init(void)
{
  for (int i = 0; i < MAX_STARS; ++i)
  {
    star[i].x = (uint8_t)wfRand(3, 236);
    star[i].y = (uint8_t)wfRand(4, 234);
    star[i].phase = (uint8_t)wfRand(0, 63);
    int r = wfRand(0, 99);
    star[i].tier = (uint8_t)(r < 62 ? 0 : (r < 90 ? 1 : 2));
  }
  meteor.active = false;
  meteorNext = wfMillis() + (uint32_t)wfRand(5000, 14000);
}

void Environment::drawBackground(WfCanvas &c, uint32_t now) const
{
  c.fillRect(0, 0, WF_WIDTH, WF_HEIGHT, WF_BLACK);

  for (int i = 0; i < MAX_STARS; ++i)
  {
    const WfStar &s = star[i];
    int base;
    switch (s.tier)
    {
    case 2:  base = 200; break;
    case 1:  base = 138; break;
    default: base = 74;  break;
    }
    int b = wfClamp(base + wfSin((int)(now / 420u) + s.phase) / 4, 20, 255);
    uint16_t col = wfScale(WF_STARLIGHT, (uint8_t)b);
    c.setPixel(s.x, s.y, col);

    if (s.tier == 2)
    {
      uint16_t flare = wfScale(col, 105);
      if (s.x > 0) c.setPixel(s.x - 1, s.y, flare);
      if (s.x < WF_WIDTH - 1) c.setPixel(s.x + 1, s.y, flare);
      if (s.y > 0) c.setPixel(s.x, s.y - 1, flare);
      if (s.y < WF_HEIGHT - 1) c.setPixel(s.x, s.y + 1, flare);
    }
  }

  if (meteor.active)
  {
    uint32_t elapsed = meteor.maxLife - meteor.life;
    // Envelope: fade in over the first 18%, hold, fade out over the last 35%.
    int fin = meteor.maxLife * 18 / 100 + 1;   // fade-in ticks
    int fout = meteor.maxLife * 35 / 100 + 1;  // fade-out ticks
    int env;
    if ((int)elapsed < fin)
      env = (int)elapsed * 255 / fin;
    else if (meteor.life < fout)
      env = (int)meteor.life * 255 / fout;
    else
      env = 255;
    env = wfClamp(env, 0, 255);

    int hx = meteor.x >> 7, hy = meteor.y >> 7;
    // Head glow.
    c.setPixel(hx, hy, wfScale(WF_STARLIGHT, (uint8_t)(meteor.peak * env / 255)));
    // Tail: step back along the velocity, brightness tapering off.
    for (int k = 1; k <= meteor.tail; ++k)
    {
      int tx = (int)((meteor.x - (int32_t)meteor.vx * k) >> 7);
      int ty = (int)((meteor.y - (int32_t)meteor.vy * k) >> 7);
      if (tx < 0 || tx >= WF_WIDTH || ty < 0 || ty >= WF_HEIGHT) continue;
      int taper = 255 - (k * 235 / (meteor.tail + 1));
      int b = (int)((int)meteor.peak * env * taper / (255 * 255));
      if (b <= 6) break;
      c.setPixel(tx, ty, wfScale(WF_STARLIGHT, (uint8_t)b));
    }
  }
}

void Environment::update(uint32_t now)
{
  if (!meteor.active && (int32_t)(now - meteorNext) >= 0)
  {
    // Random entry anywhere along the top / upper sides, random diagonal.
    int fromLeft = wfRand(0, 1);
    meteor.x = (int32_t)(wfRand(20, 220) << 7);
    meteor.y = (int32_t)(wfRand(6, 70) << 7);
    int speed = wfRand(190, 330);          // Q7 px per tick
    int dx = wfRand(70, 100) * speed / 100;
    int dy = wfRand(45, 75) * speed / 100;
    meteor.vx = (int16_t)(fromLeft ? dx : -dx);
    meteor.vy = (int16_t)dy;               // always trending downward
    meteor.maxLife = meteor.life = (uint8_t)wfRand(48, 76);
    meteor.peak = (uint8_t)wfRand(150, 255);
    meteor.tail = (uint8_t)wfRand(12, 22);
    meteor.active = true;
  }

  if (meteor.active)
  {
    meteor.x += meteor.vx;
    meteor.y += meteor.vy;
    if (--meteor.life == 0 || meteor.y > (WF_HEIGHT + 20) * 128 ||
        meteor.x < -30 * 128 || meteor.x > (WF_WIDTH + 30) * 128)
    {
      meteor.active = false;
      meteorNext = now + (uint32_t)wfRand(9000, 22000);
    }
  }
}
