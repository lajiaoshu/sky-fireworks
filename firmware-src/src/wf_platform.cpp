#include "wf_platform.h"

#if defined(ARDUINO)
#include <Arduino.h>
#if defined(ESP_PLATFORM)
#include <esp_random.h>
#endif

uint32_t wfMillis(void) { return (uint32_t)millis(); }

uint32_t wfRandom(void)
{
#if defined(ESP_PLATFORM)
  return esp_random();
#else
  return (uint32_t)random(0x7FFFFFFF);
#endif
}

void wfSeedRandom(void)
{
  randomSeed((unsigned long)wfRandom());
}

#else // desktop / preview build

#include <chrono>
#include <cstdlib>

uint32_t wfMillis(void)
{
  static const auto start = std::chrono::steady_clock::now();
  auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now() - start).count();
  return (uint32_t)ms;
}

uint32_t wfRandom(void)
{
  static uint32_t s = 0x9E3779B9u;
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

void wfSeedRandom(void) {}

#endif

int wfRand(int lo, int hi)
{
  if (hi <= lo) return lo;
  return lo + (int)(wfRandom() % (uint32_t)(hi - lo + 1));
}
