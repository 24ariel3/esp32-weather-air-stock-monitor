#include "lvgl.h"
#include "src/widgets/buttonmatrix/lv_buttonmatrix_private.h"
#include "sim_mocks.h"
#include "ui.h"
#include "ui_updater.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIM_W 240
#define SIM_H 320
#define STEP_MS 33
#define FRAME_BYTES (SIM_W * SIM_H * 3)

typedef enum {
  TOUCH_NONE = 0,
  TOUCH_TAP = 1,
  TOUCH_HOLD = 2,
  TOUCH_DRAG = 3,
} touch_kind_t;

static uint16_t s_fb565[SIM_W * SIM_H];
static uint8_t s_frame_rgb[FRAME_BYTES];
static uint8_t s_prev_rgb[FRAME_BYTES];
static bool s_has_prev_frame = false;

static lv_display_t *s_disp = NULL;
static lv_indev_t *s_indev = NULL;

static bool s_ptr_pressed = false;
static int32_t s_ptr_x = 0;
static int32_t s_ptr_y = 0;

static touch_kind_t s_vis_kind = TOUCH_NONE;
static int32_t s_vis_x = 0;
static int32_t s_vis_y = 0;
static int64_t s_vis_start_ms = 0;
static int64_t s_vis_release_ms = -1;
static int64_t s_clock_ms = 0;

static FILE *s_rgb_fp = NULL;
static FILE *s_tl_fp = NULL;
static bool s_recording = false;
static int s_frame_idx = 0;
static int64_t s_pending_dup_ms = 0;
static char s_out_dir[512];

static uint32_t sim_tick_cb(void) { return (uint32_t)s_clock_ms; }

static void sim_flush_cb(lv_display_t *disp, const lv_area_t *area,
                         uint8_t *px_map) {
  const uint16_t *src = (const uint16_t *)px_map;
  int32_t w = area->x2 - area->x1 + 1;
  for (int32_t y = area->y1; y <= area->y2; ++y) {
    memcpy(&s_fb565[y * SIM_W + area->x1], src, (size_t)w * sizeof(uint16_t));
    src += w;
  }
  lv_display_flush_ready(disp);
}

static void sim_indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
  (void)indev;
  data->point.x = s_ptr_x;
  data->point.y = s_ptr_y;
  data->state = s_ptr_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void fb565_to_rgb24(uint8_t *dst) {
  for (int i = 0; i < SIM_W * SIM_H; ++i) {
    uint16_t c = s_fb565[i];
    uint8_t r5 = (uint8_t)((c >> 11) & 0x1F);
    uint8_t g6 = (uint8_t)((c >> 5) & 0x3F);
    uint8_t b5 = (uint8_t)(c & 0x1F);
    dst[i * 3 + 0] = (uint8_t)((r5 << 3) | (r5 >> 2));
    dst[i * 3 + 1] = (uint8_t)((g6 << 2) | (g6 >> 4));
    dst[i * 3 + 2] = (uint8_t)((b5 << 3) | (b5 >> 2));
  }
}

static void compute_touch_visual(bool *active, const char **kind_str,
                                 float *alpha, float *radius_scale) {
  *active = false;
  *kind_str = "none";
  *alpha = 0.0f;
  *radius_scale = 1.0f;
  if (s_vis_kind == TOUCH_NONE) return;

  if (s_vis_kind == TOUCH_TAP) {
    *kind_str = "tap";
    if (s_ptr_pressed) {
      *active = true;
      *alpha = 0.85f;
      *radius_scale = 1.0f;
    } else if (s_vis_release_ms >= 0) {
      int64_t fade = s_clock_ms - s_vis_release_ms;
      if (fade >= 0 && fade < 200) {
        float t = (float)fade / 200.0f;
        *active = true;
        *alpha = 0.85f * (1.0f - t);
        *radius_scale = 1.0f + 0.45f * t;
      } else {
        s_vis_kind = TOUCH_NONE;
      }
    }
  } else if (s_vis_kind == TOUCH_HOLD) {
    *kind_str = "hold";
    if (s_ptr_pressed) {
      int64_t held = s_clock_ms - s_vis_start_ms;
      float p = held < 450 ? (float)held / 450.0f : 1.0f;
      *active = true;
      *alpha = 0.90f;
      *radius_scale = 0.75f + 0.55f * p;
    } else if (s_vis_release_ms >= 0) {
      int64_t fade = s_clock_ms - s_vis_release_ms;
      if (fade >= 0 && fade < 180) {
        float t = (float)fade / 180.0f;
        *active = true;
        *alpha = 0.90f * (1.0f - t);
        *radius_scale = 1.30f + 0.25f * t;
      } else {
        s_vis_kind = TOUCH_NONE;
      }
    }
  } else if (s_vis_kind == TOUCH_DRAG) {
    *kind_str = "drag";
    if (s_ptr_pressed) {
      *active = true;
      *alpha = 0.90f;
      *radius_scale = 1.05f;
    } else if (s_vis_release_ms >= 0) {
      int64_t fade = s_clock_ms - s_vis_release_ms;
      if (fade >= 0 && fade < 160) {
        *active = true;
        *alpha = 0.90f * (1.0f - (float)fade / 160.0f);
        *radius_scale = 1.05f;
      } else {
        s_vis_kind = TOUCH_NONE;
      }
    }
  }
}

static void flush_pending_frame(void) {
  if (!s_has_prev_frame || s_pending_dup_ms <= 0) return;
  if (s_frame_idx > 0) fprintf(s_tl_fp, ",\n");
  fprintf(s_tl_fp, "  {\"dt_ms\": %lld, \"touch\": null}",
          (long long)s_pending_dup_ms);
  fwrite(s_prev_rgb, 1, FRAME_BYTES, s_rgb_fp);
  s_frame_idx++;
  s_pending_dup_ms = 0;
}

static void emit_frame(int dt_ms) {
  if (!s_recording) return;
  fb565_to_rgb24(s_frame_rgb);

  bool t_active = false;
  const char *t_kind = "none";
  float t_alpha = 0.0f;
  float t_scale = 1.0f;
  compute_touch_visual(&t_active, &t_kind, &t_alpha, &t_scale);

  if (!t_active && s_has_prev_frame &&
      memcmp(s_prev_rgb, s_frame_rgb, FRAME_BYTES) == 0 &&
      s_pending_dup_ms > 0) {
    s_pending_dup_ms += dt_ms;
    return;
  }

  flush_pending_frame();

  if (!t_active) {
    memcpy(s_prev_rgb, s_frame_rgb, FRAME_BYTES);
    s_has_prev_frame = true;
    s_pending_dup_ms = dt_ms;
    return;
  }

  s_has_prev_frame = false;
  if (s_frame_idx > 0) fprintf(s_tl_fp, ",\n");
  fprintf(s_tl_fp,
          "  {\"dt_ms\": %d, \"touch\": {\"x\": %d, \"y\": %d, \"kind\": \"%s\", "
          "\"alpha\": %.3f, \"scale\": %.3f, \"hold_p\": %.3f}}",
          dt_ms, (int)s_vis_x, (int)s_vis_y, t_kind, t_alpha, t_scale,
          (t_kind[0] == 'h')
              ? ((s_clock_ms - s_vis_start_ms) < 450
                     ? (float)(s_clock_ms - s_vis_start_ms) / 450.0f
                     : 1.0f)
              : 1.0f);
  fwrite(s_frame_rgb, 1, FRAME_BYTES, s_rgb_fp);
  s_frame_idx++;
}

static void step_ms(int total_ms) {
  int remaining = total_ms;
  while (remaining > 0) {
    int dt = remaining > STEP_MS ? STEP_MS : remaining;
    s_clock_ms += dt;
    sim_mocks_set_time_us(sim_mocks_get_time_us() + (int64_t)dt * 1000LL);
    sim_mocks_tick();
    lv_tick_inc((uint32_t)dt);
    lv_timer_handler();
    emit_frame(dt);
    remaining -= dt;
  }
}

static void begin_recording(const char *name) {
  char rgb_path[600], tl_path[600];
  snprintf(rgb_path, sizeof(rgb_path), "%s/%s.rgb24", s_out_dir, name);
  snprintf(tl_path, sizeof(tl_path), "%s/%s.json", s_out_dir, name);
  s_rgb_fp = fopen(rgb_path, "wb");
  s_tl_fp = fopen(tl_path, "w");
  assert(s_rgb_fp && s_tl_fp);
  fprintf(s_tl_fp, "{\"width\": %d, \"height\": %d, \"frames\": [\n", SIM_W,
          SIM_H);
  s_recording = true;
  s_frame_idx = 0;
  s_has_prev_frame = false;
  s_pending_dup_ms = 0;
}

static void end_recording(void) {
  if (!s_recording) return;
  flush_pending_frame();
  fprintf(s_tl_fp, "\n]}\n");
  fclose(s_rgb_fp);
  fclose(s_tl_fp);
  s_rgb_fp = NULL;
  s_tl_fp = NULL;
  s_recording = false;
}

static void save_snip(const char *name) {
  step_ms(STEP_MS);
  lv_refr_now(s_disp);
  fb565_to_rgb24(s_frame_rgb);
  char path[600];
  snprintf(path, sizeof(path), "%s/%s.rgb24", s_out_dir, name);
  FILE *fp = fopen(path, "wb");
  assert(fp);
  fwrite(s_frame_rgb, 1, FRAME_BYTES, fp);
  fclose(fp);
}

static void obj_center(lv_obj_t *obj, int32_t *ox, int32_t *oy) {
  assert(obj != NULL);
  lv_obj_update_layout(lv_screen_active());
  lv_area_t a;
  lv_obj_get_coords(obj, &a);
  *ox = (a.x1 + a.x2) / 2;
  *oy = (a.y1 + a.y2) / 2;
}

static void tap_xy(int32_t x, int32_t y, int hold_ms, int post_ms) {
  s_ptr_x = x;
  s_ptr_y = y;
  s_ptr_pressed = true;
  s_vis_kind = TOUCH_TAP;
  s_vis_x = x;
  s_vis_y = y;
  s_vis_start_ms = s_clock_ms;
  s_vis_release_ms = -1;
  step_ms(hold_ms);

  s_ptr_pressed = false;
  s_vis_release_ms = s_clock_ms;
  step_ms(post_ms);
}

static void tap_obj(lv_obj_t *obj, int post_ms) {
  int32_t x, y;
  obj_center(obj, &x, &y);
  tap_xy(x, y, 99, post_ms);
}

static void long_press_obj(lv_obj_t *obj, int hold_ms, int post_ms) {
  int32_t x, y;
  obj_center(obj, &x, &y);
  s_ptr_x = x;
  s_ptr_y = y;
  s_ptr_pressed = true;
  s_vis_kind = TOUCH_HOLD;
  s_vis_x = x;
  s_vis_y = y;
  s_vis_start_ms = s_clock_ms;
  s_vis_release_ms = -1;
  step_ms(hold_ms);

  s_ptr_pressed = false;
  s_vis_release_ms = s_clock_ms;
  step_ms(post_ms);
}

static bool tap_kbd_key(const char *key_label, int post_ms) {
  assert(ui_Keyboard != NULL);
  lv_obj_update_layout(lv_screen_active());
  lv_buttonmatrix_t *btnm = (lv_buttonmatrix_t *)ui_Keyboard;
  lv_area_t kb_coords;
  lv_obj_get_coords(ui_Keyboard, &kb_coords);

  for (uint32_t i = 0; i < btnm->btn_cnt; ++i) {
    const char *txt = lv_buttonmatrix_get_button_text(ui_Keyboard, i);
    if (txt && strcmp(txt, key_label) == 0) {
      lv_area_t ba = btnm->button_areas[i];
      int32_t cx = kb_coords.x1 + (ba.x1 + ba.x2) / 2;
      int32_t cy = kb_coords.y1 + (ba.y1 + ba.y2) / 2;
      tap_xy(cx, cy, 66, post_ms);
      return true;
    }
  }
  return false;
}

static void type_kbd_text(const char *text, int key_gap_ms) {
  for (size_t i = 0; text[i]; ++i) {
    char ch = text[i];
    if (ch >= 'A' && ch <= 'Z') {
      if (lv_keyboard_get_mode(ui_Keyboard) != LV_KEYBOARD_MODE_TEXT_UPPER) {
        assert(tap_kbd_key("ABC", 99));
      }
      char key[2] = {ch, '\0'};
      assert(tap_kbd_key(key, key_gap_ms));
    } else if (ch >= 'a' && ch <= 'z') {
      if (lv_keyboard_get_mode(ui_Keyboard) != LV_KEYBOARD_MODE_TEXT_LOWER) {
        assert(tap_kbd_key("abc", 99));
      }
      char key[2] = {ch, '\0'};
      assert(tap_kbd_key(key, key_gap_ms));
    } else if (ch >= '0' && ch <= '9') {
      if (lv_keyboard_get_mode(ui_Keyboard) != LV_KEYBOARD_MODE_SPECIAL) {
        assert(tap_kbd_key("1#", 99));
      }
      char key[2] = {ch, '\0'};
      assert(tap_kbd_key(key, key_gap_ms));
    } else if (ch == ' ') {
      assert(tap_kbd_key(" ", key_gap_ms));
    }
  }
}

static void select_dropdown_option(lv_obj_t *dd, uint32_t opt_idx, int post_ms) {
  assert(lv_dropdown_get_option_count(dd) > opt_idx);
  tap_obj(dd, 230);
  lv_obj_t *list = lv_dropdown_get_list(dd);
  assert(list != NULL && !lv_obj_has_flag(list, LV_OBJ_FLAG_HIDDEN));
  lv_obj_update_layout(list);
  lv_obj_t *lbl = lv_obj_get_child(list, 0);
  assert(lbl != NULL);
  const lv_font_t *font = lv_obj_get_style_text_font(list, LV_PART_MAIN);
  int32_t line_space = lv_obj_get_style_text_line_space(list, LV_PART_MAIN);
  int32_t font_h = lv_font_get_line_height(font);

  lv_area_t list_coords, lbl_coords;
  lv_obj_get_coords(list, &list_coords);
  lv_obj_get_coords(lbl, &lbl_coords);
  int32_t cx = (list_coords.x1 + list_coords.x2) / 2;
  int32_t cy = lbl_coords.y1 + (int32_t)opt_idx * (font_h + line_space) + font_h / 2;
  assert(cy >= list_coords.y1 && cy <= list_coords.y2);
  tap_xy(cx, cy, 99, post_ms);
}

static void drag_slider(lv_obj_t *slider, int val_from, int val_to, int step_cnt) {
  lv_obj_update_layout(lv_screen_active());
  lv_area_t a;
  lv_obj_get_coords(slider, &a);
  int32_t min_v = lv_slider_get_min_value(slider);
  int32_t max_v = lv_slider_get_max_value(slider);
  int32_t x_min = a.x1 + 2;
  int32_t x_max = a.x2 - 2;
  int32_t y = (a.y1 + a.y2) / 2;

  int32_t x0 = x_min + ((x_max - x_min) * (val_from - min_v)) / (max_v - min_v);
  int32_t x1 = x_min + ((x_max - x_min) * (val_to - min_v)) / (max_v - min_v);

  s_ptr_x = x0;
  s_ptr_y = y;
  s_ptr_pressed = true;
  s_vis_kind = TOUCH_DRAG;
  s_vis_x = x0;
  s_vis_y = y;
  s_vis_start_ms = s_clock_ms;
  s_vis_release_ms = -1;
  step_ms(99);

  for (int i = 1; i <= step_cnt; ++i) {
    int32_t nx = x0 + ((x1 - x0) * i) / step_cnt;
    s_ptr_x = nx;
    s_vis_x = nx;
    step_ms(66);
  }

  s_ptr_pressed = false;
  s_vis_release_ms = s_clock_ms;
  step_ms(260);
}

static void init_sim(void) {
  sim_mocks_reset();
  s_clock_ms = 0;
  s_ptr_pressed = false;
  s_vis_kind = TOUCH_NONE;

  lv_init();
  lv_tick_set_cb(sim_tick_cb);

  s_disp = lv_display_create(SIM_W, SIM_H);
  static uint16_t draw_buf[SIM_W * 40];
  lv_display_set_buffers(s_disp, draw_buf, NULL, sizeof(draw_buf),
                         LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(s_disp, sim_flush_cb);

  s_indev = lv_indev_create();
  lv_indev_set_type(s_indev, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(s_indev, sim_indev_read_cb);

  ui_init();
  ui_updater_init();

  /* Run initial 1s ui_update_timer_cb so all widgets populate cleanly */
  step_ms(1100);
}

static void run_hero_scenario(void) {
  begin_recording("hero_overview");
  step_ms(1300);

  /* Tap Day 1 forecast to expand */
  tap_obj(ui_PanelForecastDay1, 1300);
  /* Tap VOO card (Stock 2) to expand */
  tap_obj(ui_Panel8, 1600);
  /* Collapse both */
  tap_obj(ui_Panel74, 450);
  tap_obj(ui_PanelStock2Extra, 1000);

  /* Tap Header bar (target ui_LabelDate so ui_ImageWifiConn doesn't intercept) */
  tap_obj(ui_LabelDate, 1400);

  /* Step through Network -> Stocks -> Weather -> Settings tabs */
  tap_obj(lv_tabview_get_tab_button(ui_TabView1, 1), 1400);
  tap_obj(lv_tabview_get_tab_button(ui_TabView1, 2), 1400);
  tap_obj(lv_tabview_get_tab_button(ui_TabView1, 3), 1700);

  /* Tap BACK to return to Screen1 */
  tap_obj(ui_ButtonSettingsCancel, 1400);
  end_recording();
}

static void wait_for_scan_done(void) {
  for (int t = 0; t < 3000; t += STEP_MS) {
    if (!lv_obj_has_flag(ui_ButtonNetworkScan, LV_OBJ_FLAG_HIDDEN) &&
        lv_dropdown_get_option_count(ui_DropdownFoundNetworks) >= 2) {
      return;
    }
    step_ms(STEP_MS);
  }
  assert(0 && "Wi-Fi scan did not populate dropdown in time");
}

static void wait_for_label_text(lv_obj_t *lbl, const char *expected) {
  for (int t = 0; t < 3000; t += STEP_MS) {
    const char *txt = lv_label_get_text(lbl);
    if (txt && strcmp(txt, expected) == 0) return;
    step_ms(STEP_MS);
  }
  assert(0 && "Expected label text did not appear in time");
}

static void wait_for_label_not_text(lv_obj_t *lbl, const char *not_expected) {
  for (int t = 0; t < 3000; t += STEP_MS) {
    const char *txt = lv_label_get_text(lbl);
    if (txt && strcmp(txt, not_expected) != 0) return;
    step_ms(STEP_MS);
  }
  assert(0 && "Label text did not refresh in time");
}

static void run_wifi_scenario(void) {
  /* Navigate into Network tab cleanly before recording */
  tap_obj(ui_LabelDate, 350);

  begin_recording("feature_wifi_setup");
  step_ms(700);
  /* Tap SCAN -> spinner spins until ui_update_timer_cb populates dropdown */
  tap_obj(ui_ButtonNetworkScan, 200);
  wait_for_scan_done();
  step_ms(400);
  /* Open dropdown and pick GuestNet (idx 1, unsaved so password clears) */
  select_dropdown_option(ui_DropdownFoundNetworks, 1, 450);
  /* Type password on ui_Keyboard */
  type_kbd_text("home24", 120);
  step_ms(300);
  /* Tap CONNECT -> Connecting... -> Connected */
  tap_obj(ui_ButtonNetworkOK, 200);
  wait_for_label_text(ui_LabelNetworkStatus, "Connected");
  step_ms(700);
  /* Tap BACK to Screen1 */
  tap_obj(ui_ButtonNetworkCancel, 900);
  end_recording();
}

static void run_stock_scenario(void) {
  begin_recording("feature_stock_change");
  step_ms(700);
  /* Long-press QCOM card (Slot 1) -> navigates to Stocks tab */
  long_press_obj(ui_Panel7, 520, 500);
  /* Type NVDA ticker on ui_Keyboard */
  type_kbd_text("NVDA", 120);
  step_ms(300);
  /* Tap SET (ui_ButtonStockOK) -> "Saved!" and queues quote refresh */
  tap_obj(ui_ButtonStockOK, 500);
  /* Tap BACK -> returns to Screen1 and waits for live NVDA quote refresh */
  tap_obj(ui_ButtonStockCancel, 200);
  wait_for_label_not_text(ui_LabelStock1Price, "$");
  step_ms(1100);
  end_recording();
}

static void run_weather_scenario(void) {
  begin_recording("feature_weather_city");
  step_ms(700);
  /* Long-press Day 1 forecast -> Weather tab (shows Tel Aviv + coords) */
  long_press_obj(ui_PanelForecastDay1, 520, 700);
  /* Backspace "Tel Aviv" (8 chars) */
  for (int i = 0; i < 8; ++i) {
    assert(tap_kbd_key(LV_SYMBOL_BACKSPACE, 66));
  }
  /* Type "London" */
  type_kbd_text("London", 110);
  step_ms(300);
  /* Tap SET -> Looking up... -> coords resolve */
  tap_obj(ui_ButtonWeatherOK, 200);
  wait_for_label_text(ui_LabelWeatherStatus, "51.5074, -0.1278");
  step_ms(700);
  /* Tap BACK -> Screen1 updated with London forecast */
  tap_obj(ui_ButtonWeatherCancel, 1200);
  end_recording();
}

static void run_settings_scenario(void) {
  /* Open Screen2 and jump directly to Settings tab */
  tap_obj(ui_LabelDate, 200);
  tap_obj(lv_tabview_get_tab_button(ui_TabView1, 3), 250);

  begin_recording("feature_settings");
  step_ms(1100);
  /* Drag brightness slider down from 100% -> 40%, then up to 85% */
  drag_slider(ui_SliderSettingsScreenBrightness, 100, 40, 12);
  step_ms(500);
  drag_slider(ui_SliderSettingsScreenBrightness, 40, 85, 10);
  step_ms(1200);
  end_recording();
}

static void run_snips_scenario(void) {
  /* 1. Screen1 Dashboard */
  save_snip("screen1_dashboard");

  /* 2. Screen1 Expanded (Day 1 forecast + VOO stock extra) */
  tap_obj(ui_PanelForecastDay1, 200);
  tap_obj(ui_Panel8, 200);
  save_snip("screen1_expanded");

  /* Collapse and go to Screen2 */
  tap_obj(ui_Panel74, 150);
  tap_obj(ui_PanelStock2Extra, 150);
  tap_obj(ui_LabelDate, 300);

  /* 3. Network tab (run scan so dropdown is realistically populated) */
  tap_obj(ui_ButtonNetworkScan, 200);
  wait_for_scan_done();
  save_snip("screen2_network");

  /* 4. Stocks tab */
  tap_obj(lv_tabview_get_tab_button(ui_TabView1, 1), 250);
  save_snip("screen2_stocks");

  /* 5. Weather tab (pre-fill Tel Aviv & lat/lon by long-pressing forecast or via Weather long-press) */
  tap_obj(ui_ButtonStockCancel, 250);
  long_press_obj(ui_PanelForecastDay1, 520, 300);
  save_snip("screen2_weather");

  /* 6. Settings tab */
  tap_obj(lv_tabview_get_tab_button(ui_TabView1, 3), 250);
  save_snip("screen2_settings");
}

int main(int argc, char **argv) {
  if (argc < 3) {
    fprintf(stderr, "Usage: %s <hero|wifi|stock|weather|settings|snips> <out_dir>\n",
            argv[0]);
    return 2;
  }
  const char *scenario = argv[1];
  snprintf(s_out_dir, sizeof(s_out_dir), "%s", argv[2]);

  init_sim();

  if (strcmp(scenario, "hero") == 0) run_hero_scenario();
  else if (strcmp(scenario, "wifi") == 0) run_wifi_scenario();
  else if (strcmp(scenario, "stock") == 0) run_stock_scenario();
  else if (strcmp(scenario, "weather") == 0) run_weather_scenario();
  else if (strcmp(scenario, "settings") == 0) run_settings_scenario();
  else if (strcmp(scenario, "snips") == 0) run_snips_scenario();
  else {
    fprintf(stderr, "Unknown scenario: %s\n", scenario);
    return 2;
  }

  return 0;
}
