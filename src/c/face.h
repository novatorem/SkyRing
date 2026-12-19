#pragma once
#include <pebble.h>

typedef struct {
  /* weather, from the phone (saved between runs) */
  int have, temp, real, lo, hi, wind, wlo, whi, rise, set, art;
  /* filled in at draw time */
  int battery, charging, connected, wday, mday, month, phase;
} Face;

#define ART_W 181
#define ART_H 150
#define WEATHER_BG 1   /* 1 = show near-black weather-matched Japanese linework, 0 = pure black */

int art_pick(const Face *f, int minutes);
void face_draw(GContext *c, const Face *f, int hour, int min);
