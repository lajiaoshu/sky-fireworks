#pragma once

#include <stdint.h>

/* Time in milliseconds. Arduino: millis(). Preview: steady_clock. */
uint32_t wfMillis(void);

/* 32-bit pseudo random. Arduino: esp_random() when available. */
uint32_t wfRandom(void);

/* Uniform integer in [lo, hi]. */
int wfRand(int lo, int hi);

/* Initialise the random seed; called once from setup(). */
void wfSeedRandom(void);
