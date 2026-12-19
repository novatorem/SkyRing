#pragma once
/* The few Pebble SDK calls src/c/face.c makes, so the drawing code can run in a browser (see build.py). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef union { uint8_t argb; } GColor8;
typedef GColor8 GColor;
#include "colors.h"
typedef struct { int16_t x, y; } GPoint;
#define GPoint(a, b) ((GPoint){(a), (b)})
typedef void GContext;
#define TRIG_MAX_ANGLE 65536
#define TRIG_MAX_RATIO 65535
int32_t atan2_lookup(int y, int x);
int32_t sin_lookup(int32_t angle);
int32_t cos_lookup(int32_t angle);
void js_stroke(int argb);
void js_pixel(int x, int y);
bool js_is24(void);
#define graphics_context_set_stroke_color(c, k) js_stroke((k).argb)
static inline void graphics_draw_pixel(GContext *c, GPoint p) { js_pixel(p.x, p.y); }
#define clock_is_24h_style js_is24
