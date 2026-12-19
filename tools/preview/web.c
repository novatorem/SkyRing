/* Entry point for the browser preview: runs the real face_draw on a fixed weather snapshot. */
#include <pebble.h>
#include "face.h"

void render(int hour, int min, int temp, int wind, int battery, int wday, int mday, int month,
            int real, int lo, int hi, int wlo, int whi, int phase, int charging, int connected, int art) {
  Face f = {.have = 1, .temp = temp, .wind = wind, .rise = 465, .set = 980, .art = art,
            .battery = battery, .charging = charging, .connected = connected,
            .wday = wday, .mday = mday, .month = month, .real = real, .lo = lo, .hi = hi,
            .wlo = wlo, .whi = whi, .phase = phase};
  face_draw(0, &f, hour, min);
}
