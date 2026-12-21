#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include "boot_sequence.h"
#include <ctype.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#ifndef LAINSHELL_DATADIR_DEFAULT
#define LAINSHELL_DATADIR_DEFAULT "/usr/local/share/lainwm"
#endif

#define V_W 1024
#define V_H 768
#define NODE_COUNT 9
#define SYSTEM_COUNT 7
#define PI 3.14159265358979323846

static Display *dpy;
static int scr, sw, sh, vx, vy;
static double scale;
static Window root, hub;
static Pixmap back;
static GC gc;
static XFontStruct *font;
static XImage *avatar, *avatar_scaled;
static unsigned long c_black, c_blue, c_violet, c_cyan, c_teal;
static unsigned long c_yellow, c_white, c_dim, c_panel, c_panel_line, c_gray;
static int selected = 8, hovered = -1, page_open, system_open, system_selected;
static int show_avatar = 1, dry;
static int node_x[NODE_COUNT], node_y[NODE_COUNT];
static double elapsed_seconds;
static char app_cmd[5][256] = {
  "xterm -fn fixed -fg '#d7d8e6' -bg '#05050c' -geometry 100x30",
  "xdg-open .", "xdg-open https://lainarchive.com/", "wired", "psyche"
};

typedef struct { const char *code, *title, *type, *description; int assessed; } ArchiveNode;
static const ArchiveNode nodes[NODE_COUNT] = {
  { "Tda001", "Touko's Diary",       "Tda / DIARY",      "Private notes from Touko's archive.", 0 },
  { "Lda086", "Lain's Diary",        "Lda / DIARY",      "Personal records. Site A / level 04.", 0 },
  { "Cou041", "Counseling Record",   "Cou / COUNSELING", "Recorded session from the clinic.", 1 },
  { "Dia015", "Clinical Diagnosis",  "Dia / DIAGNOSIS",  "A report indexed by the life database.", 1 },
  { "Dc1015", "Digital Camera",      "Dc / VIDEO",      "Visual record recovered from the Wired.", 0 },
  { "P2-017", "Polytan Fragment",    "P2 / OBJECT",     "An item connected to Lain's bear.", 1 },
  { "SSkn03", "Saisei-kun",          "SSkn / UPDATE",   "Player data update; more nodes available.", 0 },
  { "GaTE02", "Site B Gate Pass",    "GaTE / ACCESS",   "Access key for the second site.", 1 },
  { "TaK010", "Lain / Short Message", "TaK / VOICE",      "A short message addressed to the listener.", 0 }
};

static const char *system_items[SYSTEM_COUNT] = {
  "TERMINAL / open console", "FILES / open home", "WIRED / open archive",
  "PSYCHE / open media", "CONFIG / desktop settings", "POWER OFF", "RESTART"
};

static unsigned long color(const char *name) {
  XColor c, exact;
  if (!XAllocNamedColor(dpy, DefaultColormap(dpy, scr), name, &c, &exact))
    return BlackPixel(dpy, scr);
  return c.pixel;
}

static int sx(int x) { return vx + (int) (x * scale + 0.5); }
static int sy(int y) { return vy + (int) (y * scale + 0.5); }
static unsigned int ss(int n) { unsigned int v = (unsigned int) (n * scale + 0.5); return v ? v : 1; }
static int lx(int x) { return (int) ((x - vx) / scale); }
static int ly(int y) { return (int) ((y - vy) / scale); }

static void set_fg(unsigned long px) { XSetForeground(dpy, gc, px); }
static void fill_rect(int x, int y, int w, int h, unsigned long px) {
  set_fg(px); XFillRectangle(dpy, back, gc, sx(x), sy(y), ss(w), ss(h));
}
static void line(int x1, int y1, int x2, int y2, unsigned long px) {
  set_fg(px); XDrawLine(dpy, back, gc, sx(x1), sy(y1), sx(x2), sy(y2));
}
static void ellipse(int x, int y, int w, int h, unsigned long px) {
  set_fg(px); XDrawArc(dpy, back, gc, sx(x), sy(y), ss(w), ss(h), 0, 360 * 64);
}
static void draw_text(int x, int baseline, unsigned long px, const char *s) {
  set_fg(px); XSetFont(dpy, gc, font->fid);
  XDrawString(dpy, back, gc, sx(x), sy(baseline), s, (int) strlen(s));
}
static int text_width(const char *s) { return XTextWidth(font, s, (int) strlen(s)); }

static int ppm_token(FILE *f, char *out, size_t cap) {
  int c; size_t n = 0;
  do {
    c = fgetc(f);
    if (c == '#') while (c != '\n' && c != EOF) c = fgetc(f);
  } while (c != EOF && isspace(c));
  if (c == EOF) return 0;
  do {
    if (n + 1 < cap) out[n++] = (char) c;
    c = fgetc(f);
  } while (c != EOF && !isspace(c));
  out[n] = 0;
  return 1;
}

static unsigned long rgb_pixel(unsigned char r, unsigned char g, unsigned char b) {
  Visual *v = DefaultVisual(dpy, scr);
  unsigned long out = 0, masks[3] = { v->red_mask, v->green_mask, v->blue_mask };
  unsigned char values[3] = { r, g, b };
  int k;
  for (k = 0; k < 3; k++) {
    unsigned long mask = masks[k], maxv, val;
    int shift = 0;
    while (mask && !(mask & 1UL)) { mask >>= 1; shift++; }
    maxv = mask;
    val = ((unsigned long) values[k] * maxv + 127UL) / 255UL;
    out |= val << shift;
  }
  return out;
}

static XImage *load_ppm(const char *path) {
  FILE *f = fopen(path, "rb");
  char tok[64]; int w, h, maxval, x, y;
  unsigned char *rgb;
  XImage *img;
  size_t bytes;
  if (!f) return 0;
  if (!ppm_token(f, tok, sizeof tok) || strcmp(tok, "P6") ||
      !ppm_token(f, tok, sizeof tok)) { fclose(f); return 0; }
  w = atoi(tok);
  if (!ppm_token(f, tok, sizeof tok)) { fclose(f); return 0; }
  h = atoi(tok);
  if (!ppm_token(f, tok, sizeof tok)) { fclose(f); return 0; }
  maxval = atoi(tok);
  if (w < 1 || h < 1 || w > 4096 || h > 4096 || maxval != 255) { fclose(f); return 0; }
  bytes = (size_t) w * (size_t) h * 3;
  rgb = (unsigned char *) malloc(bytes);
  if (!rgb || fread(rgb, 1, bytes, f) != bytes) { free(rgb); fclose(f); return 0; }
  fclose(f);
  img = XCreateImage(dpy, DefaultVisual(dpy, scr), (unsigned int) DefaultDepth(dpy, scr),
                     ZPixmap, 0, 0, (unsigned int) w, (unsigned int) h, 32, 0);
  if (!img) { free(rgb); return 0; }
  img->data = (char *) calloc((size_t) img->bytes_per_line, (size_t) h);
  if (!img->data) { XDestroyImage(img); free(rgb); return 0; }
  for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
    size_t i = ((size_t) y * (size_t) w + (size_t) x) * 3;
    XPutPixel(img, x, y, rgb_pixel(rgb[i], rgb[i + 1], rgb[i + 2]));
  }
  free(rgb);
  return img;
}

static XImage *find_avatar(void) {
  const char *env = getenv("LAINWM_DATADIR");
  const char *candidates[4]; char a[1024], b[1024]; int i;
  candidates[0] = "data/backgrounds/lain-avatar.ppm";
  snprintf(a, sizeof a, "%s/backgrounds/lain-avatar.ppm", env ? env : LAINSHELL_DATADIR_DEFAULT);
  candidates[1] = a;
  snprintf(b, sizeof b, "%s/../share/lainwm/backgrounds/lain-avatar.ppm", ".");
  candidates[2] = b; candidates[3] = 0;
  for (i = 0; candidates[i]; i++) {
    if (access(candidates[i], R_OK) == 0) {
      XImage *img = load_ppm(candidates[i]);
      if (img) return img;
    }
  }
  return 0;
}

static void scale_avatar(void) {
  int x, y, width, height;
  if (avatar_scaled) { XDestroyImage(avatar_scaled); avatar_scaled = 0; }
  if (!avatar) return;
  width = (int) ss(avatar->width);
  height = (int) ss(avatar->height);
  avatar_scaled = XCreateImage(dpy, DefaultVisual(dpy, scr),
    (unsigned int) DefaultDepth(dpy, scr), ZPixmap, 0, 0,
    (unsigned int) width, (unsigned int) height, 32, 0);
  if (!avatar_scaled) return;
  avatar_scaled->data = (char *) calloc((size_t) avatar_scaled->bytes_per_line,
                                       (size_t) height);
  if (!avatar_scaled->data) {
    XDestroyImage(avatar_scaled);
    avatar_scaled = 0;
    return;
  }
  for (y = 0; y < height; y++) for (x = 0; x < width; x++) {
    int source_x = (int) ((long) x * avatar->width / width);
    int source_y = (int) ((long) y * avatar->height / height);
    XPutPixel(avatar_scaled, x, y, XGetPixel(avatar, source_x, source_y));
  }
}

static void run(const char *cmd) {
  if (fork() == 0) {
    setsid(); execl("/bin/sh", "sh", "-c", cmd, (char *) 0); _exit(127);
  }
}

static void power_cmd(const char *env, const char *fallback) {
  const char *cmd = getenv(env);
  if (!cmd || !*cmd) cmd = fallback;
  if (dry) { printf("DRY: %s\n", cmd); fflush(stdout); }
  else run(cmd);
}

static void load_rc(void) {
  const char *home = getenv("HOME"); char path[512], buf[1024]; int i;
  FILE *f;
  if (!home) return;
  snprintf(path, sizeof path, "%s/.lainshellrc", home);
  f = fopen(path, "r"); if (!f) return;
  for (i = 0; i < 5 && fgets(buf, sizeof buf, f); i++) {
    size_t n = strcspn(buf, "\r\n"); buf[n] = 0;
    if (n && n < sizeof app_cmd[i]) memcpy(app_cmd[i], buf, n + 1);
  }
  fclose(f);
}

static double wall_time(void) {
  struct timeval tv; gettimeofday(&tv, 0);
  return (double) tv.tv_sec + (double) tv.tv_usec / 1000000.0;
}

static void node_position(int i, double t, int *x, int *y, double *depth) {
  double angle = 0.80 + (2.0 * PI * i / NODE_COUNT) + t * 0.075;
  double z = sin(angle);
  *x = (int) (512 + cos(angle) * 350);
  *y = (int) (392 + z * 188);
  *depth = 0.5 + 0.5 * (z + 1.0) / 2.0;
}

static void draw_background(double t) {
  int i;
  fill_rect(0, 0, V_W, V_H, c_black);

  for (i = 0; i < 70; i++) {
    int x = (i * 137 + 47) % V_W;
    int y = (i * 83 + 19) % V_H;
    fill_rect(x, y, (i % 7 == 0) ? 2 : 1, 1, (i % 3) ? c_dim : c_teal);
  }
  for (i = 7; i < V_H; i += 8) line(0, i, V_W, i, c_panel);

  ellipse(150, 175, 724, 430, c_violet);
  ellipse(195, 236, 634, 302, c_dim);
  ellipse(255, 316, 514, 150, c_teal);
  ellipse(185, 345, 654, 90, c_blue);
  line(512, 108, 512, 662, c_dim);
  line(98, 392, 926, 392, c_blue);
  line(153, 245, 868, 536, c_dim);
  line(164, 545, 851, 228, c_blue);

  for (i = 0; i < 7; i++) {
    int y = 146 + i * 72 + (int) (sin(t * 0.35 + i) * 6.0);
    line(80 + i * 19, y, 230 + i * 9, y - 18, (i % 2) ? c_blue : c_teal);
    line(780 - i * 11, y + 27, 942 - i * 8, y + 11, c_violet);
  }
}

static void draw_avatar(void) {
  int x = 402, y = 304;
  if (!show_avatar || !avatar_scaled) {
    ellipse(421, 264, 182, 246, c_teal);
    ellipse(446, 287, 132, 200, c_violet);
    return;
  }

  set_fg(c_teal); XSetLineAttributes(dpy, gc, ss(2), LineSolid, CapButt, JoinMiter);
  XDrawRectangle(dpy, back, gc, sx(x - 4), sy(y - 4),
                 (unsigned int) avatar_scaled->width + 8, (unsigned int) avatar_scaled->height + 8);
  XPutImage(dpy, back, gc, avatar_scaled, 0, 0, sx(x), sy(y),
            (unsigned int) avatar_scaled->width, (unsigned int) avatar_scaled->height);
  XSetLineAttributes(dpy, gc, 1, LineSolid, CapButt, JoinMiter);
}

static void draw_node(int i, double t) {
  int x, y, r, code_w;
  double depth;
  unsigned long edge, face;
  node_position(i, t, &x, &y, &depth);
  node_x[i] = x; node_y[i] = y;
  r = 22 + (int) (depth * 11);
  edge = i == selected ? c_cyan : nodes[i].assessed ? c_gray : c_violet;
  face = i == selected ? c_blue : c_panel_line;
  set_fg(face); XFillArc(dpy, back, gc, sx(x - r), sy(y - r / 2), ss(r * 2), ss(r), 0, 360 * 64);
  set_fg(edge); XSetLineAttributes(dpy, gc, ss(i == selected ? 3 : 1), LineSolid, CapButt, JoinMiter);
  XDrawArc(dpy, back, gc, sx(x - r), sy(y - r / 2), ss(r * 2), ss(r), 0, 360 * 64);
  XSetLineAttributes(dpy, gc, 1, LineSolid, CapButt, JoinMiter);
  line(x - r + 9, y, x + r - 9, y, i == selected ? c_cyan : c_dim);
  if (i == selected) {
    ellipse(x - r - 8, y - r / 2 - 7, r * 2 + 16, r + 14, c_cyan);
    code_w = text_width(nodes[i].code);
    draw_text(x - code_w / 2, y + r / 2 + 23, c_yellow, nodes[i].code);
  } else {
    code_w = text_width(nodes[i].code);
    draw_text(x - code_w / 2, y + r / 2 + 19, depth > 0.55 ? c_white : c_dim, nodes[i].code);
  }
}

static void draw_hud(void) {
  int i;
  draw_text(38, 39, c_cyan, "LIF / NETWORK NAVIGATOR");
  line(38, 51, 255, 51, c_blue);
  draw_text(40, 70, c_dim, "USER / LOCAL SESSION");
  draw_text(765, 42, c_violet, "SITE A");
  draw_text(829, 42, c_yellow, "level.04");
  draw_text(822, 63, c_teal, "LINK / ACTIVE");
  line(38, 690, 986, 690, c_dim);
  draw_text(40, 716, c_cyan, "ARROWS / MOVE");
  draw_text(220, 716, c_white, "ENTER / OPEN");
  draw_text(394, 716, c_dim, "ESC / BACK");
  draw_text(526, 716, c_yellow, "F1 / SYSTEM");
  draw_text(808, 716, c_dim, "LainWM / WIRED");
  draw_text(44, 657, c_dim, "INDEXED DATA / SITE A");
  for (i = 0; i < 13; i++) {
    int h = 4 + ((i * 19 + 7) % 20);
    fill_rect(44 + i * 12, 642 - h, 5, h, (i % 4 == 0) ? c_violet : c_teal);
  }
}

static void draw_selected_label(void) {
  const ArchiveNode *n = &nodes[selected];
  int right = 984, tw = text_width(n->code);
  draw_text(right - tw, 579, c_yellow, n->code);
  tw = text_width(n->type);
  draw_text(right - tw, 601, c_cyan, n->type);
  tw = text_width(n->assessed ? "ASSESSED / REPLAY AVAILABLE" : "NEW DATA / NOT ASSESSED");
  draw_text(right - tw, 624, n->assessed ? c_gray : c_white,
            n->assessed ? "ASSESSED / REPLAY AVAILABLE" : "NEW DATA / NOT ASSESSED");
}

static void draw_file_panel(void) {
  const ArchiveNode *n = &nodes[selected];
  int x = 256, y = 210, w = 512, h = 342;
  fill_rect(x, y, w, h, c_panel);
  line(x, y, x + w, y, c_violet); line(x, y, x, y + h, c_blue);
  line(x + w, y, x + w, y + h, c_blue); line(x, y + h, x + w, y + h, c_violet);
  fill_rect(x + 1, y + 1, w - 2, 35, c_blue);
  draw_text(x + 18, y + 24, c_white, "DATA FILE / NODE INFORMATION");
  draw_text(x + w - 48, y + 24, c_yellow, "X");
  draw_text(x + 24, y + 82, c_yellow, n->code);
  draw_text(x + 24, y + 111, c_white, n->title);
  line(x + 24, y + 127, x + w - 24, y + 127, c_dim);
  draw_text(x + 24, y + 158, c_cyan, n->type);
  draw_text(x + 24, y + 194, c_white, n->description);
  draw_text(x + 24, y + 230, c_dim, "DATABASE / SITE A / LEVEL 04");
  draw_text(x + 24, y + 274, c_teal, "ENTER / ACCESS FILE");
  draw_text(x + 272, y + 274, c_yellow, "ESC / RETURN TO NODE MAP");
}

static void draw_system_panel(void) {
  int i, x = 292, y = 174, w = 440, h = 420;
  fill_rect(x, y, w, h, c_panel);
  line(x, y, x + w, y, c_violet); line(x, y, x, y + h, c_blue);
  line(x + w, y, x + w, y + h, c_blue); line(x, y + h, x + w, y + h, c_violet);
  fill_rect(x + 1, y + 1, w - 2, 37, c_blue);
  draw_text(x + 18, y + 25, c_white, "SYSTEM / CONNECTIONS");
  draw_text(x + 20, y + 66, c_cyan, "LOCAL NAVI / AVAILABLE SERVICES");
  for (i = 0; i < SYSTEM_COUNT; i++) {
    int row_y = y + 88 + i * 39;
    if (i == system_selected) {
      fill_rect(x + 12, row_y - 23, w - 24, 31, c_panel_line);
      line(x + 12, row_y + 8, x + w - 12, row_y + 8, c_cyan);
    }
    draw_text(x + 24, row_y, i == system_selected ? c_yellow : c_white, system_items[i]);
  }
  draw_text(x + 20, y + h - 19, c_dim, "UP / DOWN SELECT     ENTER / CONNECT     ESC / CLOSE");
}

static void draw_scene(void) {
  int i;
  draw_background(elapsed_seconds);

  for (i = 0; i < NODE_COUNT; i++) {
    int x, y; double depth;
    node_position(i, elapsed_seconds, &x, &y, &depth);
    line(512, 392, x, y, (i == selected || i == hovered) ? c_blue : c_dim);
    line(x, 110, x, 660, depth > 0.62 ? c_dim : c_panel_line);
  }
  draw_avatar();
  for (i = 0; i < NODE_COUNT; i++) draw_node(i, elapsed_seconds);
  draw_hud();
  draw_selected_label();
  if (page_open) draw_file_panel();
  if (system_open) draw_system_panel();
  XCopyArea(dpy, back, hub, gc, 0, 0, (unsigned int) sw, (unsigned int) sh, 0, 0);
  XFlush(dpy);
}

static int hit_node(int x, int y) {
  int i, best = -1; long best_d = 0x7fffffffL;
  x = lx(x); y = ly(y);
  for (i = 0; i < NODE_COUNT; i++) {
    long dx = x - node_x[i], dy = y - node_y[i];
    long d = dx * dx + dy * dy;
    if (d < best_d && labs(dx) < 54 && labs(dy) < 40) { best = i; best_d = d; }
  }
  return best;
}

static void launch_system_item(int which) {
  if (which >= 0 && which < 5) run(app_cmd[which]);
  else if (which == 5) power_cmd("LAINSHELL_POWEROFF", "poweroff");
  else if (which == 6) power_cmd("LAINSHELL_REBOOT", "reboot");
}

static void update_geometry(void) {
  double ax = (double) sw / V_W, ay = (double) sh / V_H;
  scale = ax < ay ? ax : ay;
  if (scale <= 0.0) scale = 1.0;
  vx = (sw - (int) (V_W * scale)) / 2;
  vy = (sh - (int) (V_H * scale)) / 2;
  if (back) XFreePixmap(dpy, back);
  back = XCreatePixmap(dpy, hub, (unsigned int) sw, (unsigned int) sh,
                       (unsigned int) DefaultDepth(dpy, scr));
  scale_avatar();
}

static void open_system(void) { system_open = !system_open; page_open = 0; }

static void system_key(KeySym key) {
  if (key == XK_Up) system_selected = (system_selected + SYSTEM_COUNT - 1) % SYSTEM_COUNT;
  else if (key == XK_Down) system_selected = (system_selected + 1) % SYSTEM_COUNT;
  else if (key == XK_Return || key == XK_KP_Enter) {
    int item = system_selected; system_open = 0; launch_system_item(item);
  } else if (key == XK_Escape || key == XK_F1) system_open = 0;
}

static void handle_key(XKeyEvent *event) {
  KeySym key = XLookupKeysym(event, 0);
  if (system_open) { system_key(key); return; }
  if (key == XK_F1) { open_system(); return; }
  if (key == XK_Escape) { page_open = 0; return; }
  if (page_open) {
    if (key == XK_Return || key == XK_KP_Enter) page_open = 0;
    return;
  }
  if (key == XK_Left || key == XK_Up || key == XK_a || key == XK_A)
    selected = (selected + NODE_COUNT - 1) % NODE_COUNT;
  else if (key == XK_Right || key == XK_Down || key == XK_d || key == XK_D)
    selected = (selected + 1) % NODE_COUNT;
  else if (key == XK_Return || key == XK_KP_Enter || key == XK_space) page_open = 1;
  else if (key == XK_s || key == XK_S) open_system();
}

int main(int argc, char **argv) {
  int do_welcome = 1, do_term = 0, i;
  int last_clicked_node = -1;
  Time last_click_time = 0;
  XSetWindowAttributes attr;
  struct timeval timeout;
  int fd;
  for (i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--no-welcome")) do_welcome = 0;
    else if (!strcmp(argv[i], "--no-terminal")) do_term = 0;
    else if (!strcmp(argv[i], "--terminal")) do_term = 1;
    else if (!strcmp(argv[i], "--no-navi")) show_avatar = 0;
    else { fprintf(stderr, "uso: lainshell [--no-welcome] [--no-navi] [--no-terminal] [--terminal]\n"); return 2; }
  }
  dry = getenv("LAINSHELL_DRY") != 0;
  signal(SIGCHLD, SIG_IGN);
  if (!(dpy = XOpenDisplay(0))) { fprintf(stderr, "lainshell: sem display\n"); return 1; }
  scr = DefaultScreen(dpy); root = RootWindow(dpy, scr);
  sw = DisplayWidth(dpy, scr); sh = DisplayHeight(dpy, scr);
  gc = XCreateGC(dpy, root, 0, 0);
  font = XLoadQueryFont(dpy, "-*-fixed-medium-r-*-*-14-*-*-*-*-*-iso8859-1");
  if (!font) font = XLoadQueryFont(dpy, "fixed");
  if (!font) { fprintf(stderr, "lainshell: nenhuma fonte X disponivel\n"); return 1; }

  c_black = color("#03030a"); c_blue = color("#203bd0");
  c_violet = color("#5550b5"); c_cyan = color("#46d7c5"); c_teal = color("#168d91");
  c_yellow = color("#f0dc66"); c_white = color("#d9dcef"); c_dim = color("#3a3c59");
  c_panel = color("#080b18"); c_panel_line = color("#151a36"); c_gray = color("#777b96");
  load_rc();
  if (do_welcome) boot_sequence_run(dpy, scr, root, font);
  else boot_sequence_install_background(dpy, scr, root);

  memset(&attr, 0, sizeof attr);
  attr.override_redirect = True; attr.background_pixel = c_black;
  attr.event_mask = ExposureMask | KeyPressMask | ButtonPressMask | PointerMotionMask |
                    StructureNotifyMask | FocusChangeMask;
  hub = XCreateWindow(dpy, root, 0, 0, (unsigned int) sw, (unsigned int) sh, 0,
                      CopyFromParent, InputOutput, CopyFromParent,
                      CWOverrideRedirect | CWBackPixel | CWEventMask, &attr);
  XStoreName(dpy, hub, "LainWM / Wired Node Navigator");
  XMapRaised(dpy, hub);
  XSetInputFocus(dpy, hub, RevertToParent, CurrentTime);
  update_geometry();
  avatar = find_avatar();
  scale_avatar();
  if (!avatar) fprintf(stderr, "lainshell: avatar PPM nao encontrado; usando orbita abstrata\n");
  if (do_term) run(app_cmd[0]);
  fd = ConnectionNumber(dpy);

  for (;;) {
    double start = wall_time();
    while (XPending(dpy)) {
      XEvent e; XNextEvent(dpy, &e);
      if (e.type == Expose) {  }
      else if (e.type == ConfigureNotify) {
        sw = e.xconfigure.width; sh = e.xconfigure.height; update_geometry();
      } else if (e.type == KeyPress && e.xkey.window == hub) handle_key(&e.xkey);
      else if (e.type == MotionNotify && e.xmotion.window == hub && !page_open && !system_open) {
        hovered = hit_node(e.xmotion.x, e.xmotion.y);
        if (hovered >= 0) selected = hovered;
      } else if (e.type == ButtonPress && e.xbutton.window == hub) {
        if (e.xbutton.button == Button3) open_system();
        else if (system_open) {
          int row = (ly(e.xbutton.y) - 174 - 88) / 39;
          if (row >= 0 && row < SYSTEM_COUNT) {
            system_selected = row; system_open = 0; launch_system_item(row);
          }
        } else if (page_open) page_open = 0;
        else {
          int found = hit_node(e.xbutton.x, e.xbutton.y);
          if (found >= 0) {
            if (found == last_clicked_node &&
                e.xbutton.time >= last_click_time && e.xbutton.time - last_click_time <= 350)
              page_open = 1;
            selected = found;
            last_clicked_node = found;
            last_click_time = e.xbutton.time;
          }
          XSetInputFocus(dpy, hub, RevertToParent, CurrentTime);
        }
      }
    }
    elapsed_seconds += wall_time() - start;
    draw_scene();

    {
      fd_set fds; FD_ZERO(&fds); FD_SET(fd, &fds);
      timeout.tv_sec = 0; timeout.tv_usec = 33000;
      select(fd + 1, &fds, 0, 0, &timeout);
    }
  }
  return 0;
}
