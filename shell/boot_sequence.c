#include "boot_sequence.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#ifndef LAINSHELL_DATADIR_DEFAULT
#define LAINSHELL_DATADIR_DEFAULT "/usr/local/share/lainwm"
#endif

#define BOOT_DURATION_MS 14500
#define BOOT_FRAME_US    50000
#define BOOT_BG_R        17
#define BOOT_BG_G        25
#define BOOT_BG_B        40

typedef struct {
  int width;
  int height;
  unsigned char *rgb;
} BootImage;

typedef struct {
  int x;
  int y;
  const char *title;
  const char *line1;
  const char *line2;
  const char *line3;
} BootCard;

static const BootCard cards[] = {
  { 0, 0, "PROMPT / SHELL", "Ready for input", "LOCAL NODE : LAINRS", "TTY 01 / INPUT READY" },
  { 0, 0, "FILES / WORKSPACE", "Desktop objects", "Index : 284 entries", "Workspace 01 / HOME" },
  { 0, 0, "WIRED / NETWORK", "Connection stable", "Route : local / 01", "Signal : 4 of 4" },
  { 0, 0, "PSYCHE / CONTEXT", "Memory interface", "Cache : mounted", "Session : persistent" },
  { 0, 0, "TOOLS / LAINWM", "Window manager", "X11 : ready", "Workspace 01 / 04" }
};

static unsigned long boot_color(Display *dpy, int screen,
                                unsigned char r, unsigned char g,
                                unsigned char b) {
  XColor c, exact;
  Colormap cmap = DefaultColormap(dpy, screen);
  c.red = (unsigned short) (r * 257U);
  c.green = (unsigned short) (g * 257U);
  c.blue = (unsigned short) (b * 257U);
  c.flags = DoRed | DoGreen | DoBlue;
  if (XAllocColor(dpy, cmap, &c)) return c.pixel;
  if (XAllocNamedColor(dpy, cmap, "#111928", &c, &exact)) return c.pixel;
  return BlackPixel(dpy, screen);
}

static int ppm_token(FILE *fp, char *out, size_t cap) {
  int c;
  size_t n = 0;
  do {
    c = fgetc(fp);
    if (c == '#') {
      do { c = fgetc(fp); } while (c != EOF && c != '\n');
    }
  } while (c != EOF && isspace((unsigned char) c));
  if (c == EOF) return 0;
  do {
    if (n + 1 < cap) out[n++] = (char) c;
    c = fgetc(fp);
  } while (c != EOF && !isspace((unsigned char) c));
  if (c == '\r') {
    int next = fgetc(fp);
    if (next != '\n' && next != EOF) ungetc(next, fp);
  }
  out[n] = '\0';
  return n != 0;
}

static int load_ppm_path(const char *path, BootImage *image) {
  FILE *fp = fopen(path, "rb");
  char token[64];
  unsigned long bytes;
  if (!fp) return 0;
  if (!ppm_token(fp, token, sizeof token) || strcmp(token, "P6") != 0 ||
      !ppm_token(fp, token, sizeof token)) {
    fclose(fp);
    return 0;
  }
  image->width = atoi(token);
  if (!ppm_token(fp, token, sizeof token)) { fclose(fp); return 0; }
  image->height = atoi(token);
  if (!ppm_token(fp, token, sizeof token) || atoi(token) != 255 ||
      image->width < 1 || image->height < 1 ||
      image->width > 8192 || image->height > 8192) {
    fclose(fp);
    return 0;
  }
  bytes = (unsigned long) image->width * (unsigned long) image->height * 3UL;
  if (bytes > 201326592UL) { fclose(fp); return 0; }
  image->rgb = (unsigned char *) malloc((size_t) bytes);
  if (!image->rgb) { fclose(fp); return 0; }
  if (fread(image->rgb, 1, (size_t) bytes, fp) != (size_t) bytes) {
    free(image->rgb);
    image->rgb = 0;
    fclose(fp);
    return 0;
  }
  fclose(fp);
  return 1;
}

static int load_ppm(Display *dpy, BootImage *image) {
  char path[4096];
  char exe[2048];
  char *slash;
  const char *dir = getenv("LAINWM_DATADIR");
  ssize_t n;
  memset(image, 0, sizeof *image);
  if (dir && *dir &&
      snprintf(path, sizeof path, "%s/backgrounds/lain-boot.ppm", dir) > 0 &&
      load_ppm_path(path, image)) return 1;
  if (snprintf(path, sizeof path, "%s/backgrounds/lain-boot.ppm",
               LAINSHELL_DATADIR_DEFAULT) > 0 && load_ppm_path(path, image)) return 1;
  n = readlink("/proc/self/exe", exe, sizeof exe - 1);
  if (n > 0) {
    exe[n] = '\0';
    slash = strrchr(exe, '/');
    if (slash) {
      *slash = '\0';
      if (snprintf(path, sizeof path, "%s/data/backgrounds/lain-boot.ppm", exe) > 0 &&
          load_ppm_path(path, image)) return 1;
      if (snprintf(path, sizeof path, "%s/../share/lainwm/backgrounds/lain-boot.ppm", exe) > 0 &&
          load_ppm_path(path, image)) return 1;
    }
  }
  if (load_ppm_path("data/backgrounds/lain-boot.ppm", image)) return 1;
  fprintf(stderr, "lainshell: arte de boot nao encontrada; usando abertura tipografica\n");
  (void) dpy;
  return 0;
}

static unsigned long elapsed_ms(const struct timeval *start,
                                const struct timeval *now) {
  long seconds = (long) (now->tv_sec - start->tv_sec);
  long micros = (long) (now->tv_usec - start->tv_usec);
  return (unsigned long) (seconds * 1000L + micros / 1000L);
}

static unsigned long masked_component(unsigned char value, unsigned long mask) {
  unsigned int shift = 0;
  unsigned long max_value;
  if (!mask) return 0;
  while (((mask >> shift) & 1UL) == 0UL && shift < sizeof(mask) * 8U - 1U) shift++;
  max_value = mask >> shift;
  return ((((unsigned long) value * max_value + 127UL) / 255UL) << shift) & mask;
}

static unsigned long rgb_pixel(const Visual *visual,
                               unsigned char r, unsigned char g,
                               unsigned char b) {
  return masked_component(r, visual->red_mask) |
         masked_component(g, visual->green_mask) |
         masked_component(b, visual->blue_mask);
}

static unsigned char blend(unsigned char from, unsigned char to, int amount) {
  int value = ((int) from * (255 - amount) + (int) to * amount + 127) / 255;
  if (value < 0) value = 0;
  if (value > 255) value = 255;
  return (unsigned char) value;
}

static int clamp_byte(int v) {
  if (v < 0) return 0;
  if (v > 255) return 255;
  return v;
}

static int triangle(unsigned long tick) {
  int p = (int) (tick % 1200UL);
  if (p > 600) p = 1200 - p;
  return (p * 255) / 600;
}

static void fit_geometry(const BootImage *source, int sw, int sh,
                         int *x0, int *y0, int *dw, int *dh) {
  double scale_x = (double) sw / (double) source->width;
  double scale_y = (double) sh / (double) source->height;
  double scale = scale_x < scale_y ? scale_x : scale_y;
  *dw = (int) (source->width * scale + 0.5);
  *dh = (int) (source->height * scale + 0.5);
  if (*dw < 1) *dw = 1;
  if (*dh < 1) *dh = 1;
  *x0 = (sw - *dw) / 2;
  *y0 = (sh - *dh) / 2;
}

static int fog_alpha(int x, int y, int sw, int sh, int progress) {
  static const int starts[4][2] = { { 0, 0 }, { 255, 0 }, { 0, 255 }, { 255, 255 } };
  static const int ends[4][2] = { { 145, 160 }, { 110, 180 }, { 190, 100 }, { 110, 90 } };
  int radius = ((sw < sh ? sw : sh) * (24 + 73 * progress / 255)) / 100;
  int max_alpha = 165 * progress / 255;
  int best = 0;
  int i;
  if (radius < 1) return 0;
  for (i = 0; i < 4; i++) {
    int cxp = starts[i][0] + (ends[i][0] - starts[i][0]) * progress / 255;
    int cyp = starts[i][1] + (ends[i][1] - starts[i][1]) * progress / 255;
    int cx = sw * cxp / 255;
    int cy = sh * cyp / 255;
    long dx = x - cx;
    long dy = y - cy;
    long r2 = (long) radius * radius;
    long d2 = dx * dx + dy * dy;
    int alpha;
    if (d2 >= r2) continue;
    alpha = (int) ((r2 - d2) * max_alpha / r2);
    if (alpha > best) best = alpha;
  }
  return best;
}

static void dotted_rgb(int x, int y, unsigned char *r,
                       unsigned char *g, unsigned char *b) {
  static const unsigned char paper[3] = { 235, 233, 219 };
  int p = ((x & 3) == 1 && (y & 3) == 1) ? 1 : 0;
  int soft = ((x & 3) == 2 && (y & 3) == 2) ? 1 : 0;
  *r = (unsigned char) (p ? 156 : soft ? 214 : paper[0]);
  *g = (unsigned char) (p ? 154 : soft ? 212 : paper[1]);
  *b = (unsigned char) (p ? 146 : soft ? 201 : paper[2]);
}

static void render_image(Display *dpy, int screen, Window window,
                         XImage *frame, const BootImage *source,
                         unsigned long elapsed, int phase, int phase_progress) {
  int sw = frame->width, sh = frame->height;
  int x0 = 0, y0 = 0, dw = 0, dh = 0;
  int pulse = triangle(elapsed) / 16;
  int fog_progress = phase >= 2 ? (phase == 2 ? phase_progress : phase == 3 ? 210 : 255) : 0;
  int static_progress = phase >= 3 ? (phase == 3 ? phase_progress : 255) : 0;
  int x, y;
  unsigned char br = BOOT_BG_R, bg = BOOT_BG_G, bb = BOOT_BG_B;
  Visual *visual = DefaultVisual(dpy, screen);
  if (source->rgb) fit_geometry(source, sw, sh, &x0, &y0, &dw, &dh);
  for (y = 0; y < sh; y++) {
    for (x = 0; x < sw; x++) {
      unsigned char r = br, g = bg, b = bb;
      if (source->rgb && x >= x0 && x < x0 + dw && y >= y0 && y < y0 + dh) {
        int sx = (int) ((long) (x - x0) * source->width / dw);
        int sy = (int) ((long) (y - y0) * source->height / dh);
        const unsigned char *p = source->rgb + ((size_t) sy * source->width + sx) * 3;
        r = p[0]; g = p[1]; b = p[2];
        if (phase <= 1) {
          r = (unsigned char) clamp_byte((int) r - pulse / 12);
          g = (unsigned char) clamp_byte((int) g + pulse / 20);
          b = (unsigned char) clamp_byte((int) b + pulse);
        }
        if (fog_progress) {
          int alpha = fog_alpha(x, y, sw, sh, fog_progress);
          r = blend(r, 239, alpha);
          g = blend(g, 238, alpha);
          b = blend(b, 230, alpha);
        }
      }
      if (static_progress) {
        unsigned char tr, tg, tb;
        dotted_rgb(x, y, &tr, &tg, &tb);
        r = blend(r, tr, static_progress);
        g = blend(g, tg, static_progress);
        b = blend(b, tb, static_progress);
      }
      XPutPixel(frame, x, y, rgb_pixel(visual, r, g, b));
    }
  }
  XPutImage(dpy, window, DefaultGC(dpy, screen), frame,
            0, 0, 0, 0, (unsigned int) sw, (unsigned int) sh);
}

static void draw_card(Display *dpy, Window w, GC gc, XFontStruct *font,
                      int sw, int sh, int index, int progress) {
  static const int positions[5][2] = {
    { 5, 13 }, { 38, 12 }, { 69, 29 }, { 13, 69 }, { 57, 64 }
  };
  const BootCard *card = &cards[index];
  int screen = DefaultScreen(dpy);
  int cw = sw / 4;
  int ch = sh / 9;
  int x, y;
  if (cw > 250) cw = 250;
  if (cw < 132) cw = sw - 16;
  if (ch < 76) ch = 76;
  if (ch > 90) ch = 90;
  x = (sw - cw) * positions[index][0] / 100;
  y = (sh - ch) * positions[index][1] / 100;
  if (x + cw > sw - 3) x = sw - cw - 3;
  if (y + ch > sh - 3) y = sh - ch - 3;
  XSetForeground(dpy, gc, boot_color(dpy, screen, 31, 28, 21));
  XFillRectangle(dpy, w, gc, x, y, (unsigned int) cw, (unsigned int) ch);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 245, 241, 225));
  XFillRectangle(dpy, w, gc, x + 1, y + 1, (unsigned int) (cw - 2), (unsigned int) (ch - 2));
  XSetForeground(dpy, gc, boot_color(dpy, screen, 35, 31, 23));
  XFillRectangle(dpy, w, gc, x + 1, y + 1, (unsigned int) (cw - 2), 18);
  XSetFont(dpy, gc, font->fid);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 250, 247, 231));
  XDrawString(dpy, w, gc, x + 8, y + 14, card->title, (int) strlen(card->title));
  if (progress >= 90) {
    XSetForeground(dpy, gc, boot_color(dpy, screen, 39, 36, 28));
    XDrawString(dpy, w, gc, x + 9, y + 37, card->line1, (int) strlen(card->line1));
    XDrawString(dpy, w, gc, x + 9, y + 53, card->line2, (int) strlen(card->line2));
    XDrawString(dpy, w, gc, x + 9, y + 69, card->line3, (int) strlen(card->line3));
  }
  XSetForeground(dpy, gc, boot_color(dpy, screen, 207, 202, 183));
  XFillRectangle(dpy, w, gc, x + 8, y + ch - 8, (unsigned int) (cw - 16), 3);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 93, 142, 157));
  XFillRectangle(dpy, w, gc, x + 8, y + ch - 8,
                 (unsigned int) ((cw - 16) * progress / 255), 3);
}

static void draw_boot_hud(Display *dpy, Window w, GC gc, XFontStruct *font,
                          int sw, int sh, unsigned long elapsed, int phase) {
  static const char *labels[5] = {
    "CARRIER / SEEKING", "NODE / HANDSHAKE", "ROUTE / SYNCHRONIZING",
    "SIGNAL / RECONSTRUCTING", "NODE MAP / READY"
  };
  int x = 24, y = sh - 46, width = sw < 520 ? sw - 48 : 360;
  int percent = (int) (elapsed * 100 / BOOT_DURATION_MS);
  int screen = DefaultScreen(dpy);
  if (percent > 100) percent = 100;
  XSetForeground(dpy, gc, boot_color(dpy, screen, 31, 28, 21));
  XFillRectangle(dpy, w, gc, x, y, (unsigned int) width, 30);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 93, 142, 157));
  XSetFont(dpy, gc, font->fid);
  XDrawString(dpy, w, gc, x + 9, y + 12, "LAINRS  /  SESSION BOOT", 23);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 245, 241, 225));
  XDrawString(dpy, w, gc, x + 9, y + 25, labels[phase], (int) strlen(labels[phase]));
  XSetForeground(dpy, gc, boot_color(dpy, screen, 93, 142, 157));
  XFillRectangle(dpy, w, gc, x + width - 74, y + 20,
                 (unsigned int) (62 * percent / 100), 3);
}

static void draw_scanline(Display *dpy, Window w, GC gc, int sw, int sh,
                          unsigned long elapsed) {
  int i, screen = DefaultScreen(dpy);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 91, 125, 137));
  for (i = 0; i < 8; i++) {
    int y = (int) ((elapsed / 18UL + (unsigned long) i * 97UL) % (unsigned long) sh);
    XFillRectangle(dpy, w, gc, 0, y, (unsigned int) sw, 1);
  }
}

static void draw_desktop_preview(Display *dpy, Window w, GC gc,
                                 XFontStruct *font, int sw, int sh,
                                 int progress) {
  static const int node_pos[9][2] = {
    { 50, 17 }, { 70, 23 }, { 82, 39 }, { 79, 62 }, { 62, 79 },
    { 40, 82 }, { 22, 69 }, { 17, 47 }, { 31, 27 }
  };
  static const char *codes[9] = {
    "Tda001", "Lda086", "Cou041", "Dia015", "Dc1015",
    "P2-017", "SSkn03", "GaTE02", "TaK010"
  };
  int i, cx = sw / 2, cy = sh / 2;
  int rx = sw * 34 / 100, ry = sh * 31 / 100;
  int screen = DefaultScreen(dpy);
  XPoint figure[6];

  XSetForeground(dpy, gc, boot_color(dpy, screen, 3, 3, 10));
  XFillRectangle(dpy, w, gc, 0, 0, (unsigned int) sw, (unsigned int) sh);
  if (progress <= 0) return;

  XSetForeground(dpy, gc, boot_color(dpy, screen, 30, 27, 74));
  XDrawArc(dpy, w, gc, cx - rx, cy - ry, (unsigned int) (rx * 2),
           (unsigned int) (ry * 2), 0, 360 * 64);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 20, 49, 74));
  XDrawArc(dpy, w, gc, cx - rx * 3 / 4, cy - ry * 2 / 3,
           (unsigned int) (rx * 3 / 2), (unsigned int) (ry * 4 / 3), 0, 360 * 64);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 17, 48, 66));
  XDrawLine(dpy, w, gc, cx, cy - ry - 30, cx, cy + ry + 30);
  XDrawLine(dpy, w, gc, cx - rx - 30, cy, cx + rx + 30, cy);

  for (i = 0; i < 9; i++) {
    int x = sw * node_pos[i][0] / 100;
    int y = sh * node_pos[i][1] / 100;
    int reveal = progress - i * 18;
    if (reveal <= 0) continue;
    XSetForeground(dpy, gc, boot_color(dpy, screen, 27, 43, 88));
    XDrawLine(dpy, w, gc, cx, cy, x, y);
    XSetForeground(dpy, gc, boot_color(dpy, screen, 7, 14, 31));
    XFillArc(dpy, w, gc, x - 13, y - 7, 26, 14, 0, 360 * 64);
    XSetForeground(dpy, gc, boot_color(dpy, screen,
      i == 8 ? 70 : 57, i == 8 ? 215 : 102, i == 8 ? 197 : 167));
    XDrawArc(dpy, w, gc, x - 13, y - 7, 26, 14, 0, 360 * 64);
    if (i == 8) {
      XDrawArc(dpy, w, gc, x - 19, y - 10, 38, 20, 0, 360 * 64);
      XSetForeground(dpy, gc, boot_color(dpy, screen, 235, 215, 111));
    } else {
      XSetForeground(dpy, gc, boot_color(dpy, screen, 126, 133, 164));
    }
    XSetFont(dpy, gc, font->fid);
    XDrawString(dpy, w, gc, x - 20, y + 24, codes[i], (int) strlen(codes[i]));
  }

  XSetForeground(dpy, gc, boot_color(dpy, screen, 8, 16, 40));
  XFillArc(dpy, w, gc, cx - 18, cy - 83, 36, 52, 0, 360 * 64);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 67, 143, 165));
  XDrawArc(dpy, w, gc, cx - 18, cy - 83, 36, 52, 0, 360 * 64);
  figure[0].x = (short) (cx - 15); figure[0].y = (short) (cy - 36);
  figure[1].x = (short) (cx - 53); figure[1].y = (short) (cy + 4);
  figure[2].x = (short) (cx - 41); figure[2].y = (short) (cy + 66);
  figure[3].x = (short) (cx + 41); figure[3].y = (short) (cy + 66);
  figure[4].x = (short) (cx + 53); figure[4].y = (short) (cy + 4);
  figure[5].x = (short) (cx + 15); figure[5].y = (short) (cy - 36);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 8, 16, 40));
  XFillPolygon(dpy, w, gc, figure, 6, Convex, CoordModeOrigin);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 45, 110, 145));
  XDrawLines(dpy, w, gc, figure, 6, CoordModeOrigin);

  XSetFont(dpy, gc, font->fid);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 70, 215, 197));
  XDrawString(dpy, w, gc, 28, 34, "LIF / NETWORK NAVIGATOR", 23);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 126, 133, 164));
  XDrawString(dpy, w, gc, 28, 53, "SERIAL EXPERIMENTS LAIN / ARCHIVE", 33);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 85, 80, 181));
  XDrawString(dpy, w, gc, sw - 150, 34, "SITE A / LEVEL 04", 17);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 70, 215, 197));
  XDrawLine(dpy, w, gc, 28, sh - 50, sw - 28, sh - 50);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 217, 220, 239));
  XDrawString(dpy, w, gc, 30, sh - 27,
              "ARROWS / MOVE     ENTER / OPEN     F1 / SYSTEM", 47);
}

static void install_dotted_root(Display *dpy, int screen, Window root) {
  Pixmap tile = XCreatePixmap(dpy, root, 4, 4, (unsigned int) DefaultDepth(dpy, screen));
  GC gc;
  if (!tile) return;
  gc = XCreateGC(dpy, tile, 0, 0);
  if (!gc) { XFreePixmap(dpy, tile); return; }
  XSetForeground(dpy, gc, boot_color(dpy, screen, 235, 233, 219));
  XFillRectangle(dpy, tile, gc, 0, 0, 4, 4);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 156, 154, 146));
  XDrawPoint(dpy, tile, gc, 1, 1);
  XSetForeground(dpy, gc, boot_color(dpy, screen, 214, 212, 201));
  XDrawPoint(dpy, tile, gc, 2, 2);
  XSetWindowBackgroundPixmap(dpy, root, tile);
  XClearWindow(dpy, root);
  XFreeGC(dpy, gc);

}

static Cursor hidden_cursor(Display *dpy, Window root) {
  static const char empty_bits[1] = { 0 };
  Pixmap source = XCreateBitmapFromData(dpy, root, empty_bits, 1, 1);
  Pixmap mask;
  XColor black;
  Cursor cursor;
  if (!source) return None;
  mask = XCreateBitmapFromData(dpy, root, empty_bits, 1, 1);
  if (!mask) { XFreePixmap(dpy, source); return None; }
  memset(&black, 0, sizeof black);
  cursor = XCreatePixmapCursor(dpy, source, mask, &black, &black, 0, 0);
  XFreePixmap(dpy, source);
  XFreePixmap(dpy, mask);
  return cursor;
}

void boot_sequence_install_background(Display *dpy, int screen, Window root) {
  install_dotted_root(dpy, screen, root);
}

void boot_sequence_run(Display *dpy, int screen, Window root,
                       XFontStruct *font) {
  int sw = DisplayWidth(dpy, screen);
  int sh = DisplayHeight(dpy, screen);
  int phase = 0;
  unsigned long elapsed = 0;
  struct timeval start, now;
  BootImage source;
  XImage *frame;
  Visual *visual = DefaultVisual(dpy, screen);
  int depth = DefaultDepth(dpy, screen);
  XSetWindowAttributes attrs;
  Window window;
  GC gc;
  Cursor cursor = hidden_cursor(dpy, root);
  unsigned long value_mask = CWOverrideRedirect | CWBackPixel | CWEventMask;
  BootImage empty = { 0, 0, 0 };
  unsigned long bg = boot_color(dpy, screen, BOOT_BG_R, BOOT_BG_G, BOOT_BG_B);
  int loaded = load_ppm(dpy, &source);
  attrs.override_redirect = True;
  attrs.background_pixel = bg;
  attrs.event_mask = ExposureMask;
  if (cursor != None) {
    attrs.cursor = cursor;
    value_mask |= CWCursor;
  }
  window = XCreateWindow(dpy, root, 0, 0, (unsigned int) sw, (unsigned int) sh,
                         0, CopyFromParent, InputOutput, CopyFromParent,
                         value_mask, &attrs);
  if (!window) {
    if (loaded) free(source.rgb);
    if (cursor != None) XFreeCursor(dpy, cursor);
    install_dotted_root(dpy, screen, root);
    return;
  }
  gc = XCreateGC(dpy, window, 0, 0);
  frame = XCreateImage(dpy, visual, (unsigned int) depth, ZPixmap, 0, 0,
                       (unsigned int) sw, (unsigned int) sh, 32, 0);
  if (frame) {
    frame->data = (char *) calloc((size_t) frame->bytes_per_line, (size_t) sh);
  }
  if (!window || !gc || !frame || !frame->data) {
    if (frame) XDestroyImage(frame);
    if (gc) XFreeGC(dpy, gc);
    if (window) XDestroyWindow(dpy, window);
    if (cursor != None) XFreeCursor(dpy, cursor);
    if (loaded) free(source.rgb);
    install_dotted_root(dpy, screen, root);
    return;
  }
  XMapRaised(dpy, window);
  XFlush(dpy);
  gettimeofday(&start, 0);
  do {
    XEvent event;
    gettimeofday(&now, 0);
    elapsed = elapsed_ms(&start, &now);
    if (elapsed >= BOOT_DURATION_MS) elapsed = BOOT_DURATION_MS - 1;
    if (elapsed < 2600) phase = 0;
    else if (elapsed < 7100) phase = 1;
    else if (elapsed < 9500) phase = 2;
    else if (elapsed < 12200) phase = 3;
    else phase = 4;
    render_image(dpy, screen, window, frame, loaded ? &source : &empty,
                 elapsed, phase,
                 phase == 2 ? (int) ((elapsed - 7100) * 210 / 2400) :
                 phase == 3 ? (int) ((elapsed - 9500) * 255 / 2700) :
                 phase == 4 ? (int) ((elapsed - 12200) * 255 / 2300) : 0);
    if (phase == 1) {
      int i;
      for (i = 0; i < 5; i++) {
        unsigned long begins = 2600UL + (unsigned long) i * 440UL;
        int reveal = elapsed > begins ? (int) ((elapsed - begins) * 255 / 400) : 0;
        if (reveal > 255) reveal = 255;
        if (reveal > 0) draw_card(dpy, window, gc, font, sw, sh, i, reveal);
      }
    } else if (phase == 2 || phase == 3) {
      int i;
      if (phase == 3) draw_scanline(dpy, window, gc, sw, sh, elapsed);
      for (i = 0; i < 5; i++) draw_card(dpy, window, gc, font, sw, sh, i, 255);
    } else if (phase == 4) {
      int progress = (int) ((elapsed - 12200) * 255 / 2300);
      draw_desktop_preview(dpy, window, gc, font, sw, sh, progress);
    }
    draw_boot_hud(dpy, window, gc, font, sw, sh, elapsed, phase);
    XFlush(dpy);
    while (XPending(dpy)) {
      XNextEvent(dpy, &event);
      if (event.type == Expose) XFlush(dpy);
    }
    usleep(BOOT_FRAME_US);
    gettimeofday(&now, 0);
    elapsed = elapsed_ms(&start, &now);
  } while (elapsed < BOOT_DURATION_MS);
  XDestroyImage(frame);
  XFreeGC(dpy, gc);
  XDestroyWindow(dpy, window);
  if (cursor != None) XFreeCursor(dpy, cursor);
  if (loaded) free(source.rgb);
  install_dotted_root(dpy, screen, root);
  XFlush(dpy);
}
