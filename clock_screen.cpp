#include <WiFi.h>
#include <time.h>
#include "lvgl.h"
#include "wifi_config.h"
#include "clock_screen.h"

#if LV_FONT_MONTSERRAT_24
  #define TEXT_FONT (&lv_font_montserrat_24)
#else
  #define TEXT_FONT LV_FONT_DEFAULT
#endif

#define TUBES   8
#define TUBE_W  94
#define TUBE_H  246
#define DOT     10      // symbol codes: 0-9 are digits
#define BLANK   11

// Wire shapes for the digits, in a 58 x 130 box (x,y pairs, -1 ends)
static const int16_t SHAPES[10][36] = {
  {29,2,45,9,53,30,55,65,53,100,45,121,29,128,13,121,5,100,3,65,5,30,13,9,29,2,-1},
  {16,24,32,2,32,127,-1},
  {5,30,11,11,29,2,47,11,53,30,46,52,4,127,55,127,-1},
  {5,2,52,2,25,54,42,59,53,76,54,100,45,119,28,127,12,121,4,108,-1},
  {42,127,42,2,3,90,56,90,-1},
  {50,2,11,2,7,60,26,52,45,59,54,78,53,103,42,121,26,127,11,122,4,110,-1},
  {45,4,24,25,10,52,4,88,11,115,29,127,48,117,54,93,47,73,30,64,14,71,5,88,-1},
  {4,2,54,2,22,127,-1},
  {29,2,47,10,51,31,42,49,29,59,12,71,4,95,11,118,29,127,47,118,54,95,46,71,29,59,16,49,7,31,11,10,29,2,-1},
  {13,126,34,105,48,78,54,42,47,15,29,3,10,13,4,37,11,57,28,66,44,59,53,42,-1}
};

static lv_point_t points[10][18];
static uint16_t point_count[10];

struct Tube { lv_obj_t *layer[3]; lv_obj_t *dot; int shown; };
static Tube tubes[TUBES];
static lv_obj_t *date_label, *status_label;

static lv_obj_t *make_box(lv_obj_t *parent, int x, int y, int w, int h,
                          uint32_t color, int radius, lv_opa_t opa = LV_OPA_COVER)
{
  lv_obj_t *o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
  lv_obj_set_style_bg_opa(o, opa, 0);
  lv_obj_set_style_radius(o, radius, 0);
  return o;
}

static lv_obj_t *make_wire(lv_obj_t *parent, int width, uint32_t color, lv_opa_t opa)
{
  lv_obj_t *l = lv_line_create(parent);
  lv_obj_set_pos(l, 16, 52);
  lv_obj_set_style_line_width(l, width, 0);
  lv_obj_set_style_line_color(l, lv_color_hex(color), 0);
  lv_obj_set_style_line_opa(l, opa, 0);
  lv_obj_set_style_line_rounded(l, true, 0);
  return l;
}

static void make_tube(Tube &t, int x)
{
  lv_obj_t *glass = make_box(lv_scr_act(), x, 8, TUBE_W, TUBE_H, 0x24100A, 40);
  lv_obj_set_style_bg_grad_color(glass, lv_color_hex(0x0B0504), 0);
  lv_obj_set_style_bg_grad_dir(glass, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_border_width(glass, 2, 0);
  lv_obj_set_style_border_color(glass, lv_color_hex(0x6A4A3C), 0);
  lv_obj_clear_flag(glass, LV_OBJ_FLAG_SCROLLABLE);

  for (int y = 50; y < 200; y += 18)                  // anode mesh
    make_box(glass, 8, y, TUBE_W - 20, 1, 0x553020, 0);
  make_box(glass, 9, 38, 3, 160, 0xFFFFFF, 2, 40);    // glass reflection

  lv_obj_t *ghost = make_wire(glass, 2, 0x7A4028, 110);   // unlit cathode
  lv_line_set_points(ghost, points[8], point_count[8]);

  t.layer[0] = make_wire(glass, 15, 0xFF3800, 55);    // outer glow
  t.layer[1] = make_wire(glass, 8,  0xFF6A00, 160);   // inner glow
  t.layer[2] = make_wire(glass, 3,  0xFFE0A0, 255);   // hot wire
  t.dot = make_box(glass, 37, 165, 16, 16, 0xFFC060, LV_RADIUS_CIRCLE);
  lv_obj_set_style_shadow_width(t.dot, 18, 0);
  lv_obj_set_style_shadow_color(t.dot, lv_color_hex(0xFF5000), 0);
  lv_obj_add_flag(t.dot, LV_OBJ_FLAG_HIDDEN);
  t.shown = -1;

  make_box(lv_scr_act(), x + 5, 248, TUBE_W - 10, 14, 0x2A2A2E, 4);   // socket
}

static void set_tube(Tube &t, int symbol)
{
  if (t.shown == symbol) return;
  t.shown = symbol;
  for (int i = 0; i < 3; i++) {
    if (symbol < 10) {
      lv_line_set_points(t.layer[i], points[symbol], point_count[symbol]);
      lv_obj_clear_flag(t.layer[i], LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(t.layer[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (symbol == DOT) lv_obj_clear_flag(t.dot, LV_OBJ_FLAG_HIDDEN);
  else               lv_obj_add_flag(t.dot, LV_OBJ_FLAG_HIDDEN);
}

static void set_text(lv_obj_t *label, const char *text)
{
  if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

static void clock_timer_cb(lv_timer_t *timer)
{
  static int last_min = -1;
  static uint32_t shift_start = 0;
  bool online = WiFi.status() == WL_CONNECTED;
  struct tm t;

  if (!getLocalTime(&t, 0)) {
    // Spin the tubes while waiting for the time
    for (int i = 0; i < TUBES; i++) set_tube(tubes[i], lv_rand(0, 9));
    set_text(status_label, online ? "SYNCING TIME..." : "CONNECTING TO WI-FI...");
    return;
  }
  set_text(status_label, online ? "" : "WI-FI LOST");

  if (t.tm_min != last_min) { last_min = t.tm_min; shift_start = lv_tick_get(); }

  int hour = t.tm_hour;
  const char *ampm = "";
#if !USE_24_HOUR
  ampm = hour < 12 ? "AM" : "PM";
  hour %= 12;
  if (hour == 0) hour = 12;
#endif

  // Seconds 30-34 show the date in the tubes as DD.MM.YY
  bool show_date = t.tm_sec >= 30 && t.tm_sec < 35;
  int a = show_date ? t.tm_mday : hour;
  int b = show_date ? t.tm_mon + 1 : t.tm_min;
  int c = show_date ? t.tm_year % 100 : t.tm_sec;
  const int value[TUBES] = {a / 10, a % 10, DOT, b / 10, b % 10, DOT, c / 10, c % 10};

  // Each new minute: digits scramble, then lock in from left to right
  uint32_t elapsed = lv_tick_elaps(shift_start);
  for (int i = 0; i < TUBES; i++) {
    bool scrambling = value[i] != DOT && elapsed < 500u + i * 130u;
    set_tube(tubes[i], scrambling ? (int)lv_rand(0, 9) : value[i]);
  }

  char day[32], buf[64];
  strftime(day, sizeof(day), "%A  %d %B %Y", &t);
  snprintf(buf, sizeof(buf), "%s   %s", day, ampm);
  set_text(date_label, buf);
}

static lv_obj_t *make_label(int y, uint32_t color)
{
  lv_obj_t *l = lv_label_create(lv_scr_act());
  lv_obj_set_width(l, 820);
  lv_obj_set_pos(l, 0, y);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_style_text_font(l, TEXT_FONT, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
  lv_label_set_text(l, "");
  return l;
}

void create_clock_screen(void)
{
  for (int d = 0; d < 10; d++) {
    int n = 0;
    while (n < 18 && SHAPES[d][n * 2] >= 0) {
      points[d][n].x = SHAPES[d][n * 2];
      points[d][n].y = SHAPES[d][n * 2 + 1];
      n++;
    }
    point_count[d] = n;
  }

  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  for (int i = 0; i < TUBES; i++) make_tube(tubes[i], 6 + i * (TUBE_W + 8));
  make_box(scr, 2, 260, 816, 18, 0x4A2A18, 5);   // wooden base

  date_label   = make_label(284, 0xFF8A20);
  status_label = make_label(30, 0x70FFB0);
  lv_obj_move_foreground(status_label);

  lv_timer_create(clock_timer_cb, 70, NULL);
}
