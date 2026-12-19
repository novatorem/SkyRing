/* Skyring for Pebble Round 2 (260x260, 64-color display):
   Smooth diagonal multi-stop weather gradients inside Oxanium stencil digits over rich, subtly
   tinted Japanese wagara/weather linework, framed by four rounded Bayer-dithered edge arcs with
   large dead-centered markers. */
#include "face.h"
#include "glyphs.h"

#define R 127           /* centre line of the four arcs: 5 px thick, flush with the screen edge */
#define LABEL_R 123     /* radius of the low/high numbers that follow an arc past its ends */
#define READING_R 113   /* radius of the current reading, tucked against an arc's inner side */
#define ART_X 40        /* top-left of the enlarged digit window */
#define ART_Y 49

enum { ART_HOARFROST = 20, ART_SUNRISE = 27, ART_SUNSET = 28, ART_DUSK = 29 };
enum { TEMP, WIND, BATTERY, SUN };

/* shared 4x4 Bayer matrix for smooth diagonal gradients and the four edge arcs */
static const uint8_t BAYER[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};

/* Darkest Pebble 64-color tint constants (channels in 0..1 only, max 85/255) */
enum {
  C_BLACK  = 0xC0, C_DKTEAL = 0xC5, C_PURPLE = 0xD1, C_OLIVE  = 0xD4, C_DKGREY = 0xD5
};

/* ---- helpers ---------------------------------------------------------------------------------- */

static inline int clamp_i(int v, int lo, int hi) {
  return v < lo ? lo : v > hi ? hi : v;
}

static inline int abs_i(int v) {
  return v < 0 ? -v : v;
}

static inline int pmod(int v, int m) {
  int r = v % m;
  return r < 0 ? r + m : r;
}

static int isqrt(int n) {
  int r = 0, b = 1 << 30;
  while (b > n) b >>= 2;
  for (; b; b >>= 2) {
    if (n >= r + b) { n -= r + b; r = (r >> 1) + b; } else r >>= 1;
  }
  return r;
}

static inline int cell_hash(int x, int y) {
  uint32_t h = (uint32_t)(x * 374761393 + y * 668265263);
  h = (h ^ (h >> 13)) * 1274126177u;
  return (int)((h >> 16) & 255);
}

/* ---- smooth diagonal 3-stop RGB gradient fills with Bayer tone smoothing ---------------------- */

static uint8_t dgrad3(int t, const int c0[3], const int c1[3], const int c2[3], int x, int y) {
  int r, g, b;
  if (t < 128) {
    int u = t * 2;
    r = c0[0] + (c1[0] - c0[0]) * u / 255;
    g = c0[1] + (c1[1] - c0[1]) * u / 255;
    b = c0[2] + (c1[2] - c0[2]) * u / 255;
  } else {
    int u = (t - 128) * 2;
    r = c1[0] + (c2[0] - c1[0]) * u / 255;
    g = c1[1] + (c2[1] - c1[1]) * u / 255;
    b = c1[2] + (c2[2] - c1[2]) * u / 255;
  }
  int th = BAYER[y & 3][x & 3] * 16 + 8;
  int rq = clamp_i((r * 3 + th) / 255, 0, 3);
  int gq = clamp_i((g * 3 + th) / 255, 0, 3);
  int bq = clamp_i((b * 3 + th) / 255, 0, 3);
  return (uint8_t)(0xC0 | (rq << 4) | (gq << 2) | bq);
}

static uint8_t theme_at(int scene, int x, int y) {
  /* smooth diagonal coordinate from top-left (0) to bottom-right (255) across the digit box */
  int lx = clamp_i(x - ART_X, 0, ART_W);
  int ly = clamp_i(y - ART_Y, 0, ART_H);
  int t = clamp_i((lx * 46 + ly * 54) * 255 / (ART_W * 46 + ART_H * 54), 0, 255);

  /* Clear / Sunny */
  if (scene == 0) {
    static const int c0[3] = {255, 252, 230}, c1[3] = {255, 224, 128}, c2[3] = {245, 148, 72};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Frosty clear winter day */
  if (scene == 19) {
    static const int c0[3] = {255, 255, 255}, c1[3] = {215, 236, 252}, c2[3] = {152, 198, 232};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Partly Cloudy */
  if (scene == 1) {
    static const int c0[3] = {230, 244, 255}, c1[3] = {255, 248, 215}, c2[3] = {138, 194, 235};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Overcast / Cloudy */
  if (scene == 2) {
    static const int c0[3] = {238, 242, 246}, c1[3] = {168, 178, 192}, c2[3] = {112, 128, 152};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Fog / Hoarfrost */
  if (scene == 20 || scene == 25) {
    static const int c0[3] = {244, 246, 248}, c1[3] = {184, 196, 206}, c2[3] = {114, 132, 146};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Rain family */
  if ((scene >= 3 && scene <= 7) || scene == 10 || scene == 33) {
    bool heavy = (scene == 6 || scene == 7 || scene == 10 || scene == 33);
    static const int lc0[3] = {196, 240, 255}, lc1[3] = {76, 178, 242}, lc2[3] = {38, 96, 196};
    static const int hc0[3] = {152, 214, 245}, hc1[3] = {48, 132, 206}, hc2[3] = {28, 72, 152};
    return heavy ? dgrad3(t, hc0, hc1, hc2, x, y) : dgrad3(t, lc0, lc1, lc2, x, y);
  }
  /* Thunderstorm / Tropical Storm / Hurricane */
  if (scene == 8 || scene == 11 || scene == 12 || scene == 21) {
    static const int c0[3] = {242, 132, 196}, c1[3] = {138, 86, 212}, c2[3] = {36, 98, 186};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Snow / Deep Freeze */
  if ((scene >= 13 && scene <= 18) || scene == 24) {
    static const int c0[3] = {255, 255, 255}, c1[3] = {196, 238, 255}, c2[3] = {118, 176, 236};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Wintry Mix / Freezing Rain */
  if (scene == 22 || scene == 23) {
    static const int c0[3] = {235, 248, 255}, c1[3] = {112, 194, 210}, c2[3] = {64, 118, 152};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Wind / Gale */
  if (scene == 9) {
    static const int c0[3] = {232, 255, 250}, c1[3] = {92, 216, 230}, c2[3] = {42, 134, 168};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Heat / Scorching */
  if (scene == 26 || scene == 32) {
    static const int c0[3] = {255, 248, 132}, c1[3] = {255, 168, 42}, c2[3] = {235, 76, 62};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Rainbow after showers */
  if (scene == 30 || scene == 31) {
    static const int c0[3] = {252, 128, 124}, c1[3] = {246, 232, 112}, c2[3] = {96, 224, 212};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Sunrise */
  if (scene == ART_SUNRISE) {
    static const int c0[3] = {178, 222, 250}, c1[3] = {255, 212, 148}, c2[3] = {248, 132, 74};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Sunset */
  if (scene == ART_SUNSET) {
    static const int c0[3] = {172, 92, 182}, c1[3] = {246, 122, 108}, c2[3] = {252, 188, 62};
    return dgrad3(t, c0, c1, c2, x, y);
  }
  /* Dusk / Twilight */
  static const int c0[3] = {72, 86, 178}, c1[3] = {148, 92, 178}, c2[3] = {242, 168, 98};
  return dgrad3(t, c0, c1, c2, x, y);
}

/* ---- subtly tinted, richer weather-matched Japanese linework backgrounds ---------------------- */

/* strictly darkest Pebble channel values (0 or 1 only — max 85/255) for near-black subtle tints */
static uint8_t weather_bg_tint(int scene) {
  if (scene == 0 || scene == 26 || scene == 32 || scene == ART_SUNRISE) return C_OLIVE;   /* (1,1,0) dim warm */
  if (scene == 8 || scene == 11 || scene == 12 || scene == 21 || scene == ART_DUSK || scene == ART_SUNSET) return C_PURPLE; /* (1,0,1) dim plum */
  if ((scene >= 3 && scene <= 7) || scene == 10 || scene == 33 || scene == 9 || scene == 22 || scene == 23 || scene == 30 || scene == 31) return C_DKTEAL; /* (0,1,1) dim teal */
  return C_DKGREY;                                                                        /* (1,1,1) dim neutral */
}

static bool weather_bg_bit(int scene, int x, int y) {
  /* Clear / Sunny / Frosty Clear / Heat: dense concentric Seigaiha-ripple rings */
  if (scene == 0 || scene == 19 || scene == 26 || scene == 32) {
    int rx = x - 130, ry = y - 130;
    int d = isqrt(rx * rx + ry * ry);
    return (d % 10) == 0;
  }

  /* Partly Cloudy / Overcast: rich overlapping Seigaiha wave scales (classic Japanese density) */
  if (scene == 1 || scene == 2) {
    int r = 16;
    int row = y / 8;
    int ox = x + ((row & 1) ? r : 0);
    int lx = pmod(ox, 2 * r) - r;
    int ly = pmod(y, 8);
    int d = isqrt(lx * lx + ly * ly);
    return d <= r && (d % 5) == 0;
  }

  /* Fog / Hoarfrost: rich tightly layered wavy kiri (mist) ribbons */
  if (scene == 20 || scene == 25) {
    int wave = abs_i(pmod(x, 32) - 16) / 3;
    return pmod(y + wave, 9) == 0;
  }

  /* Rain family: lush falling diagonal ame (rain) curtains */
  if ((scene >= 3 && scene <= 7) || scene == 10 || scene == 33) {
    bool heavy = (scene == 6 || scene == 7 || scene == 10 || scene == 33);
    int stride = heavy ? 9 : 11;
    int p = pmod(x + y * 2 / 3, stride);
    int seg = pmod(y + (x / stride) * 7, heavy ? 18 : 24);
    return p == 0 && seg < (heavy ? 13 : 14);
  }

  /* Thunderstorm: dense diagonal ame + tight rhythmic Yagasuri chevrons */
  if (scene == 8 || scene == 11 || scene == 12 || scene == 21) {
    int s = 18, col = x / s, lx = pmod(x, s);
    int shift = (col & 1) ? (s - lx) : lx;
    if (pmod(y + shift, 12) == 0) return true;
    int p = pmod(x + y * 2 / 3, 14);
    int seg = pmod(y + (x / 14) * 9, 24);
    return p == 0 && seg < 10;
  }

  /* Snow / Deep Freeze: rich staggered yuki snowfall flakes & micro-dots */
  if ((scene >= 13 && scene <= 18) || scene == 24) {
    int s = 14;
    int row = y / s;
    int ox = x + ((row & 1) ? s / 2 : 0);
    int lx = pmod(ox, s) - s / 2;
    int ly = pmod(y, s) - s / 2;
    int d = abs_i(lx) + abs_i(ly);
    return d == 3 || d == 0 || (d == 1 && cell_hash(ox / s, row) > 130);
  }

  /* Wintry Mix: dense interwoven sleet dashes + crisp diamond flecks */
  if (scene == 22 || scene == 23) {
    int p = pmod(x + y * 2 / 3, 14);
    int seg = pmod(y + (x / 14) * 7, 24);
    if (p == 0 && seg < 11) return true;
    int s = 16, row = y / s, ox = x + ((row & 1) ? s / 2 : 0);
    int lx = pmod(ox, s) - s / 2, ly = pmod(y, s) - s / 2;
    return abs_i(lx) + abs_i(ly) <= 2 && abs_i(lx) + abs_i(ly) >= 1;
  }

  /* Wind / Gale: dense dynamic horizontal Tatewaku streams */
  if (scene == 9) {
    int s = 24;
    int w = abs_i(pmod(x, s) - s / 2) / 3;
    return pmod(y + w, 9) == 0;
  }

  /* Rainbow: rich overlapping Shippo seven-treasures lattice */
  if (scene == 30 || scene == 31) {
    int r = 14;
    int cx = pmod(x, 2 * r) - r, cy = pmod(y, 2 * r) - r;
    int ox = pmod(x + r, 2 * r) - r, oy = pmod(y + r, 2 * r) - r;
    int d1 = isqrt(cx * cx + cy * cy), d2 = isqrt(ox * ox + oy * oy);
    return abs_i(d1 - r) == 0 || abs_i(d2 - r) == 0;
  }

  /* Sunrise: graceful radiating sun-burst rays meeting soft horizon rings */
  if (scene == ART_SUNRISE) {
    int rx = x - 130, ry = y - 160;
    int d = isqrt(rx * rx + ry * ry);
    if (d % 16 == 0) return true;
    if (d < 20) return false;
    int ang = pmod((int)(atan2_lookup(rx, -ry) * 360 / TRIG_MAX_ANGLE), 12);
    return ang == 0;
  }

  /* Sunset: rich flowing rising Tatewaku waves */
  if (scene == ART_SUNSET) {
    int s = 20;
    int w = abs_i(pmod(y, s) - s / 2) / 2;
    int lx = pmod(x, s);
    return abs_i(lx - w) == 0 || abs_i(lx - (s - w)) == 0;
  }

  /* Dusk / Twilight: rich classic Asanoha hemp-leaf star lattice */
  int s = 16;
  int u = pmod(x, 2 * s); if (u > s) u = 2 * s - u;
  int v = pmod(y, 2 * s); if (v > s) v = 2 * s - v;
  return abs_i(u - v) == 0 || abs_i(u + v - s) == 0 || u == 0 || v == 0;
}

static inline GColor bg_at(int scene, int x, int y) {
  if (!WEATHER_BG) return GColorBlack;
  int dx = 2 * x - 259, dy = 2 * y - 259;
  if (dx * dx + dy * dy > 260 * 260) return GColorBlack;
  if (((x + y) & 1) != 0) return GColorBlack;
  return (GColor){.argb = weather_bg_bit(scene, x, y) ? weather_bg_tint(scene) : C_BLACK};
}

static void draw_backdrop(GContext *c, int scene) {
  if (!WEATHER_BG) return;
  graphics_context_set_stroke_color(c, (GColor){.argb = weather_bg_tint(scene)});
  for (int y = 0; y < 260; y++) {
    int dy = 2 * y - 259;
    int rem = 260 * 260 - dy * dy;
    if (rem < 0) continue;
    int half = isqrt(rem) / 2;
    int x0 = clamp_i(130 - half, 0, 259), x1 = clamp_i(129 + half, 0, 259);
    int start = x0 + (((x0 + y) & 1) ? 1 : 0);
    for (int x = start; x <= x1; x += 2) {
      if (!weather_bg_bit(scene, x, y)) continue;
      graphics_draw_pixel(c, GPoint(x, y));
    }
  }
}

/* ---- pixels and glyphs ------------------------------------------------------------------------ */

static void plot_over(GContext *c, int x, int y, GColor k, GColor bg, int v) {
  GColor o = {.argb = 0xC0};
  for (int s = 0; s <= 4; s += 2) {
    int b = (bg.argb >> s) & 3, f = (k.argb >> s) & 3;
    o.argb |= (uint8_t)(((b * (3 - v) + f * v + 1) / 3) << s);
  }
  graphics_context_set_stroke_color(c, o);
  graphics_draw_pixel(c, GPoint(x, y));
}

static int cov(int g, int x, int y) {
  if (x < 0 || y < 0 || x >= GL[g].w || y >= GL[g].h) return 0;
  int n = y * GL[g].w + x;
  return (GD[GL[g].at + n / 4] >> (n % 4 * 2)) & 3;
}

static void draw(GContext *c, int g, int x, int y, int w, int h, int scene) {
  int n = GL[g].h > 2 * h ? 4 : 2;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int sum = 0;
      for (int a = 0; a < n; a++)
        for (int b = 0; b < n; b++)
          sum += cov(g, (2 * n * i + 2 * a + 1) * GL[g].w / (2 * n * w),
                        (2 * n * j + 2 * b + 1) * GL[g].h / (2 * n * h));
      int v = (sum + n * n / 2) / (n * n);
      if (!v) continue;
      GColor k = {.argb = theme_at(scene, x + i, y + j)};
      GColor bg = v == 3 ? GColorBlack : bg_at(scene, x + i, y + j);
      plot_over(c, x + i, y + j, k, bg, v);
    }
}

static int glyph_for(char ch) {
  static const char set[] = SMALL_SET;
  for (int i = 0; set[i]; i++) if (set[i] == ch) return GID_SMALL + i;
  return GID_SMALL;
}

static void text(GContext *c, const char *str, int x, int y, int w, int h, int gap, int scene) {
  int nat = -gap;
  for (int i = 0; str[i]; i++) nat += GL[glyph_for(str[i])].w + gap;
  for (int i = 0, at = 0; str[i]; i++) {
    int g = glyph_for(str[i]), x0 = x + at * w / nat, gh = GL[g].h * h / 34;
    bool slash = str[i] == '/';
    draw(c, g, x0, slash ? y : y + GL[g].dy * h / 34,
         x + (at + GL[g].w) * w / nat - x0, slash ? h : gh, scene);
    at += GL[g].w + gap;
  }
}

static void big(GContext *c, int d, int x, int cell, int h, int scene) {
  int maxw = cell > 2 ? cell - 2 : cell;
  int w = d == 1 ? cell * 74 / 100 : GL[d].w * maxw / 56;
  if (w > maxw) w = maxw;
  draw(c, d, x + (cell - w) / 2, ART_Y, w, h, scene);
}

static char *num(char *p, int v) {
  if (v < 0) { *p++ = '-'; v = -v; }
  if (v > 9) p = num(p, v / 10);
  *p++ = (char)('0' + v % 10);
  *p = 0;
  return p;
}

/* ---- colours & arcs --------------------------------------------------------------------------- */

static inline int mod_min(int m) {
  m %= 1440;
  return m < 0 ? m + 1440 : m;
}

static int sun_mins(const Face *f, int m) {
  int span = mod_min(f->set - f->rise);
  int since = mod_min(m - f->rise);
  if (since <= span) {
    int left = span - since;
    return since < left ? since : left;
  }
  int since_set = mod_min(m - f->set);
  int to_rise = mod_min(f->rise - m);
  return -(since_set < to_rise ? since_set : to_rise);
}

static const int16_t TEMP_C[][4] = {{-20,170,170,255},{-5,85,170,255},{5,85,255,255},{14,170,255,170},{20,255,255,170},{30,255,170,85}};
static const int16_t WIND_C[][4] = {{0,170,255,255},{15,170,255,170},{30,255,255,170},{45,255,170,85},{65,255,85,170}};
static const int16_t SUN_C[][4] = {{-240,0,85,170},{-100,110,85,140},{-10,170,105,140},{70,235,125,65},{180,255,170,85}};

static GColor shade(const int16_t s[][4], int n, int v10, int t) {
  int i = 1;
  while (i < n - 1 && v10 > s[i][0] * 10) i++;
  int span = (s[i][0] - s[i - 1][0]) * 10, k = v10 - s[i - 1][0] * 10;
  k = k < 0 ? 0 : k > span ? span : k;
  GColor col = {.argb = 0xC0};
  for (int j = 1; j <= 3; j++)
    col.argb |= (uint8_t)((((s[i - 1][j] + (s[i][j] - s[i - 1][j]) * k / span) * 3 + t) / 255) << (6 - 2 * j));
  return col;
}

static GColor paint(const Face *f, int kind, int k, int t) {
  if (kind == TEMP) return shade(TEMP_C, 6, f->lo * 10 + (f->hi - f->lo) * k / 100, t);
  if (kind == WIND) return shade(WIND_C, 5, f->wlo * 10 + (f->whi - f->wlo) * k / 100, t);
  if (kind == SUN) return shade(SUN_C, 5, sun_mins(f, k * 1439 / 1000) * 10, t);
  GColor lvl = f->battery <= 10 ? GColorRed : f->battery <= 20 ? GColorOrange :
               f->battery <= 60 ? GColorBlueMoon : GColorIslamicGreen, col = {.argb = 0xC0};
  int past = k - f->battery * 10, m = past <= 0 ? 0 : past >= 160 ? 255 : past * 255 / 160;
  for (int s = 0; s <= 4; s += 2) col.argb |= (uint8_t)(((((lvl.argb >> s) & 3) * (255 - m) + m + t) / 255) << s);
  return col;
}

static GColor mix(GColor under, GColor over, int n) {
  GColor out = {.argb = 0xC0};
  for (int s = 0; s <= 4; s += 2)
    out.argb |= (uint8_t)(((((under.argb >> s) & 3) * (4 - n) + ((over.argb >> s) & 3) * n + 2) / 4) << s);
  return out;
}

static GPoint polar(int r, int deg) {
  int32_t a = deg * TRIG_MAX_ANGLE / 360;
  return GPoint(130 + sin_lookup(a) * r / TRIG_MAX_RATIO, 130 - cos_lookup(a) * r / TRIG_MAX_RATIO);
}

static int disc(int u, int v, int rad) {
  int n = 0;
  for (int s = 0; s < 4; s++) {
    int su = 2 * u + (s & 1 ? 1 : -1), sv = 2 * v + (s & 2 ? 1 : -1);
    n += su * su + sv * sv <= rad * rad;
  }
  return n;
}

static void draw_bolt(GContext *c, int cx, int cy) {
  static const char *rows[11] = {
    "....##.", "...###.", "..###..", ".###...", "######.",
    ".#####.", "...###.", "..###..", ".###...", ".##....", "#......"
  };
  graphics_context_set_stroke_color(c, (GColor){.argb = 0xFC});
  for (int j = 0; j < 11; j++)
    for (int i = 0; i < 7; i++)
      if (rows[j][i] == '#') graphics_draw_pixel(c, GPoint(cx + i - 3, cy + j - 5));
}

static void draw_disconnect_dot(GContext *c, int cx, int cy) {
  graphics_context_set_stroke_color(c, GColorBlack);
  for (int j = -4; j <= 4; j++)
    for (int i = -4; i <= 4; i++) {
      int d2 = i * i + j * j;
      if (d2 > 5 && d2 <= 13) graphics_draw_pixel(c, GPoint(cx + i, cy + j));
    }
  graphics_context_set_stroke_color(c, GColorRed);
  for (int j = -2; j <= 2; j++)
    for (int i = -2; i <= 2; i++)
      if (i * i + j * j <= 5) graphics_draw_pixel(c, GPoint(cx + i, cy + j));
}

static void arc(GContext *c, const Face *f, int scene, int kind, int a, int b, int now) {
  int span = b - a;
  now = now < 0 ? 0 : now > 1000 ? 1000 : now;
  int32_t ang[3] = {a * TRIG_MAX_ANGLE / 360, b * TRIG_MAX_ANGLE / 360, (a * 10 + span * now / 100) * TRIG_MAX_ANGLE / 3600};
  int px[3], py[3];
  for (int i = 0; i < 3; i++) {
    /* markers sit dead-center on R = 124 (unclipped inside the 260x260 circle) */
    px[i] = sin_lookup(ang[i]) * (2 * R) / TRIG_MAX_RATIO;
    py[i] = -cos_lookup(ang[i]) * (2 * R) / TRIG_MAX_RATIO;
  }
  bool up = sun_mins(f, now * 1439 / 1000) >= 0;
  int terminator = cos_lookup(f->phase * TRIG_MAX_ANGLE / 1000) * 256 / TRIG_MAX_RATIO;

  int bx0 = 259, bx1 = 0, by0 = 259, by1 = 0;
  for (int i = 0; i <= 8; i++) {
    int32_t t = (a * 10 + span * 10 * i / 8) * TRIG_MAX_ANGLE / 3600;
    int cx = (259 + sin_lookup(t) * (2 * R) / TRIG_MAX_RATIO) / 2, cy = (259 - cos_lookup(t) * (2 * R) / TRIG_MAX_RATIO) / 2;
    bx0 = cx - 12 < bx0 ? cx - 12 : bx0; bx1 = cx + 12 > bx1 ? cx + 12 : bx1;
    by0 = cy - 12 < by0 ? cy - 12 : by0; by1 = cy + 12 > by1 ? cy + 12 : by1;
  }
  int rmin = (2 * R - 14), rmax = (2 * R + 14);
  for (int y = by0 < 0 ? 0 : by0; y <= by1 && y < 260; y++)
    for (int x = bx0 < 0 ? 0 : bx0; x <= bx1 && x < 260; x++) {
      int dx = 2 * x - 259, dy = 2 * y - 259, r = dx * dx + dy * dy;
      if (r < rmin * rmin || r > rmax * rmax) continue;
      int k = ((atan2_lookup(dx, -dy) * 3600 / TRIG_MAX_ANGLE - a * 10 + 9000) % 3600 - 1800) * 100 / span;
      int u = dx - px[2], v = dy - py[2];

      int dist;
      bool cap = (k < 0 || k > 1000);
      if (!cap) {
        dist = isqrt(16 * r) - 8 * R;
        if (dist < 0) dist = -dist;
      } else {
        int e0 = (dx - px[0]) * (dx - px[0]) + (dy - py[0]) * (dy - py[0]);
        int e1 = (dx - px[1]) * (dx - px[1]) + (dy - py[1]) * (dy - py[1]);
        dist = isqrt(16 * (e0 < e1 ? e0 : e1));
      }
      int cover = (20 - dist + 4) / 2;
      if (cap && dist > 17) cover = 0;
      cover = cover < 0 ? 0 : cover > 4 ? 4 : cover;
      GColor col = bg_at(scene, x, y);
      bool hit = cover > 0;
      if (hit) col = mix(col, paint(f, kind, k < 0 ? 0 : k > 1000 ? 1000 : k, BAYER[y & 3][x & 3] * 16 + 8), cover);

      /* larger, unmistakable dead-centered sun/moon disc (6 px radius, 12 px diameter) */
      if (kind == SUN && u * u + v * v <= 12 * 12) {
        int lit = 0, rim = 0;
        for (int s = 0; s < 4; s++) {
          int su = 2 * u + (s & 1 ? 1 : -1), sv = 2 * v + (s & 2 ? 1 : -1), dd = su * su + sv * sv;
          if (dd > 18 * 18) continue;
          int w = 0;
          while ((w + 1) * (w + 1) <= 18 * 18 - sv * sv) w++;
          if (up || (f->phase < 500 ? su : -su) * 256 > w * terminator) lit++;
          else if (dd > 13 * 13) rim++;
        }
        col = GColorBlack;   /* solid black fill behind both sun and unlit side of moon */
        GColor out = {.argb = 0xC0};
        for (int s = 0; s <= 4; s += 2) {
          int target = up && s == 0 ? 0 : 3;
          out.argb |= (uint8_t)(((((col.argb >> s) & 3) * (16 - 4 * lit - rim) + target * (4 * lit + rim) + 8) / 16) << s);
        }
        col = out;
        hit = true;
      } else if (kind == TEMP || kind == WIND) {
        /* larger, crisp dead-centered temp/wind marker (5.5 px halo / 3.75 px white dot) */
        int halo = disc(u, v, 22), dot = disc(u, v, 15);
        if (halo) { col = mix(mix(col, GColorBlack, halo), GColorWhite, dot); hit = true; }
      }
      if (!hit) continue;
      graphics_context_set_stroke_color(c, col);
      graphics_draw_pixel(c, GPoint(x, y));
    }
}

static void spin(GContext *c, int scene, const int *g, int n, int cx, int cy, int32_t rot, GColor ink, int mid) {
  int at[8], total = -4;
  for (int i = 0; i < n; i++) { at[i] = total + 4; total = at[i] + GL[g[i]].w; }
  int sn = sin_lookup(rot) * 256 / TRIG_MAX_RATIO, cs = cos_lookup(rot) * 256 / TRIG_MAX_RATIO;
  int reach = total / 4 + mid / 2 + 2;
  for (int y = -reach; y <= reach; y++)
    for (int x = -reach; x <= reach; x++) {
      int sum = 0;
      for (int q = 0; q < 4; q++) {
        int ox = x * 512 + (q & 1 ? 128 : -128), oy = y * 512 + (q & 2 ? 128 : -128);
        int tx = ((ox * cs + oy * sn) >> 8) + total * 128 + 128, ty = ((oy * cs - ox * sn) >> 8) + mid * 256;
        int ix = tx >> 8, iy = ty >> 8;
        for (int i = 0; i < n; i++)
          if (ix >= at[i] && ix < at[i] + GL[g[i]].w && iy - GL[g[i]].dy >= 0) sum += cov(g[i], ix - at[i], iy - GL[g[i]].dy);
      }
      if (sum > 1) plot_over(c, cx + x, cy + y, ink, bg_at(scene, cx + x, cy + y), (sum + 3) / 4 > 3 ? 3 : (sum + 3) / 4);
    }
}

static void side(GContext *c, const Face *f, int scene, int kind, int a, int b, int lo, int hi, int now, int cur) {
  int pos = hi > lo ? (now - lo) * 1000 / (hi - lo) : 500, dir = b > a ? 1 : -1;
  pos = pos < 0 ? 0 : pos > 1000 ? 1000 : pos;
  arc(c, f, scene, kind, a, b, pos);
  for (int e = 0; e < 3; e++) {
    char buf[8];
    int g[8], len = 0, ang = e == 0 ? a - dir * 9 : e == 1 ? b + dir * 9 : (a + b) / 2;
    num(buf, e == 0 ? lo : e == 1 ? hi : cur);
    for (; buf[len]; len++) g[len] = (e < 2 ? GID_LABEL : GID_READING) + (buf[len] == '-' ? 10 : buf[len] - '0');
    bool under = ang > 90 && ang < 270;
    GPoint at = polar(e < 2 ? LABEL_R : READING_R, ang);
    spin(c, scene, g, len, at.x, at.y, (((ang - (under ? 180 : 0)) % 360 + 360) % 360) * TRIG_MAX_ANGLE / 360,
         paint(f, kind, e < 2 ? e * 1000 : pos, 127), e < 2 ? 10 : 14);
  }
}

/* ---- the face --------------------------------------------------------------------------------- */

int art_pick(const Face *f, int m) {
  int since_rise = mod_min(m - f->rise);
  int since_set = mod_min(m - f->set);
  int day_len = mod_min(f->set - f->rise);
  bool day = since_rise < day_len;
  int to_rise = mod_min(f->rise - m);
  int to_set = mod_min(f->set - m);
  int a = f->art;
  if (a <= 1) {
    if (to_rise <= 30 || since_rise < 60) a = ART_SUNRISE;
    else if (to_set <= 75 || since_set < 5) a = ART_SUNSET;
    else if (since_set >= 5 && since_set < 45) a = ART_DUSK;
    else if (f->lo <= -3 && day && since_rise < 180) a = ART_HOARFROST;
  }
  return a;
}

void face_draw(GContext *c, const Face *f, int hour, int min) {
  static const char *days[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  int h = clock_is_24h_style() ? hour : (hour + 11) % 12 + 1;
  bool two = clock_is_24h_style() || h > 9;
  int hw = two ? 108 : 78, rw = 70, x = 130 - (hw + 3 + rw) / 2, cx = x + hw + 3;
  int scene = art_pick(f, hour * 60 + min);

  draw_backdrop(c, scene);

  if (two) {
    int kern = (h == 11) ? 4 : 0;
    big(c, h / 10, x + kern, 54, 162, scene);
    big(c, h % 10, x + 54 - kern, 54, 162, scene);
  } else {
    big(c, h, x, 78, 162, scene);
  }
  big(c, min / 10, cx, 35, 82, scene);
  big(c, min % 10, cx + 35, 35, 82, scene);

  char date[8], *p = date;
  if (f->mday < 10) *p++ = '0';
  p = num(p, f->mday);
  *p++ = '/';
  if (f->month < 10) *p++ = '0';
  num(p, f->month);
  text(c, days[f->wday], cx, 136, rw, 34, 5, scene);
  text(c, date, cx, 175, rw, 35, 3, scene);

  arc(c, f, scene, SUN, 232, 308, (hour * 60 + min) * 1000 / 1439);
  arc(c, f, scene, BATTERY, 128, 52, 0);
  if (f->charging) {
    GPoint bp = polar(READING_R, 90);
    draw_bolt(c, bp.x, bp.y);
  }
  if (!f->connected) {
    GPoint dp = polar(READING_R, 270);
    draw_disconnect_dot(c, dp.x, dp.y);
  }
  if (f->have) {
    side(c, f, scene, TEMP, 327, 393, f->lo, f->hi, f->real, f->temp);
    side(c, f, scene, WIND, 213, 147, f->wlo, f->whi, f->wind, f->wind);
  }
}
