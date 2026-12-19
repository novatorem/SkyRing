#include <pebble.h>
#include "face.h"

#define PERSIST_WEATHER 4   /* bumped after removing unused wagara field from Face */

static Face wx;
static Layer *canvas;

static void request_weather(void) {
  DictionaryIterator *it;
  if (app_message_outbox_begin(&it) == APP_MSG_OK) {
    dict_write_uint8(it, MESSAGE_KEY_REQ, 1);
    app_message_outbox_send();
  }
}

static void draw(Layer *layer, GContext *c) {
  time_t now = time(NULL);
  struct tm *t = localtime(&now);
  graphics_context_set_fill_color(c, GColorBlack);
  graphics_fill_rect(c, layer_get_bounds(layer), 0, GCornerNone);

  BatteryChargeState bat = battery_state_service_peek();
  wx.battery = bat.charge_percent;
  wx.charging = bat.is_charging || bat.is_plugged;
  wx.connected = connection_service_peek_pebble_app_connection();
  wx.wday = t->tm_wday;
  wx.mday = t->tm_mday;
  wx.month = t->tm_mon + 1;
  wx.phase = (int)((now - 947182440) % 2551443 * 1000LL / 2551443);
  if (wx.phase < 0) wx.phase += 1000;

  face_draw(c, &wx, t->tm_hour, t->tm_min);
}

static void on_battery(BatteryChargeState state) {
  (void)state;
  layer_mark_dirty(canvas);
}

static void on_connection(bool connected) {
  if (connected && !wx.have) request_weather();
  layer_mark_dirty(canvas);
}

static void take(DictionaryIterator *it, uint32_t key, int *to) {
  Tuple *t = dict_find(it, key);
  if (t) *to = t->value->int32;
}

static void inbox(DictionaryIterator *it, void *ctx) {
  (void)ctx;
  Face before = wx;
  take(it, MESSAGE_KEY_TEMP, &wx.temp);
  take(it, MESSAGE_KEY_REAL, &wx.real);
  take(it, MESSAGE_KEY_LO, &wx.lo);
  take(it, MESSAGE_KEY_HI, &wx.hi);
  take(it, MESSAGE_KEY_WIND, &wx.wind);
  take(it, MESSAGE_KEY_WLO, &wx.wlo);
  take(it, MESSAGE_KEY_WHI, &wx.whi);
  take(it, MESSAGE_KEY_RISE, &wx.rise);
  take(it, MESSAGE_KEY_SET, &wx.set);
  take(it, MESSAGE_KEY_ART, &wx.art);
  if (wx.art < 0 || wx.art > 33) wx.art = 0;
  if (dict_find(it, MESSAGE_KEY_TEMP)) wx.have = 1;
  if (memcmp(&before, &wx, sizeof(wx))) {
    persist_write_data(PERSIST_WEATHER, &wx, sizeof(wx));
    layer_mark_dirty(canvas);
  }
}

static void tick(struct tm *t, TimeUnits units) {
  (void)units;
  layer_mark_dirty(canvas);
  if (t->tm_min == 0) request_weather();
}

int main(void) {
  wx = (Face){.rise = 420, .set = 1080, .connected = 1};
  if (persist_get_size(PERSIST_WEATHER) == (int)sizeof(wx)) persist_read_data(PERSIST_WEATHER, &wx, sizeof(wx));
  if (wx.art < 0 || wx.art > 33) wx.art = 0;

  Window *window = window_create();
  window_set_background_color(window, GColorBlack);
  window_stack_push(window, true);
  Layer *root = window_get_root_layer(window);
  canvas = layer_create(layer_get_bounds(root));
  layer_set_update_proc(canvas, draw);
  layer_add_child(root, canvas);

  app_message_register_inbox_received(inbox);
  app_message_open(128, 32);
  battery_state_service_subscribe(on_battery);
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler = on_connection});
  tick_timer_service_subscribe(MINUTE_UNIT, tick);
  app_event_loop();

  tick_timer_service_unsubscribe();
  connection_service_unsubscribe();
  battery_state_service_unsubscribe();
  layer_destroy(canvas);
  window_destroy(window);
}
