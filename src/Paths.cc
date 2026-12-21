#include "Paths.hh"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef DATADIR_DEFAULT
#define DATADIR_DEFAULT "/usr/local/share/lainwm"
#endif

static char datadir[PATH_MAX];
static char menu_path[PATH_MAX];
static char style_path[PATH_MAX];
static int resolved = 0;

static void tidy(char *dst, size_t n, const char *src) {
  char real[PATH_MAX];
  if (realpath(src, real)) snprintf(dst, n, "%s", real);
  else snprintf(dst, n, "%s", src);
}

static int join_path(char *dst, size_t n, const char *base, const char *suffix) {
  size_t a = strlen(base), b = strlen(suffix);
  if (a >= n || b >= n - a) return 0;
  memcpy(dst, base, a);
  memcpy(dst + a, suffix, b + 1);
  return 1;
}

static int has_menu(const char *dir) {
  char p[PATH_MAX];
  if (snprintf(p, sizeof p, "%s/menu", dir) >= (int) sizeof p) return 0;
  return access(p, R_OK) == 0;
}

static void resolve(void) {
  resolved = 1;

  const char *env = getenv("LAINWM_DATADIR");
  if (env && *env && has_menu(env)) {
    snprintf(datadir, sizeof datadir, "%s", env);
    return;
  }

  char exe[PATH_MAX];
  ssize_t len = readlink("/proc/self/exe", exe, sizeof exe - 1);
  if (len > 0) {
    exe[len] = '\0';
    char *slash = strrchr(exe, '/');
    if (slash) {
      *slash = '\0';
      char cand[PATH_MAX];
      if (join_path(cand, sizeof cand, exe, "/../share/lainwm") && has_menu(cand)) {
        tidy(datadir, sizeof datadir, cand); return;
      }
      if (join_path(cand, sizeof cand, exe, "/data") && has_menu(cand)) {
        tidy(datadir, sizeof datadir, cand); return;
      }
    }
  }

  snprintf(datadir, sizeof datadir, "%s", DATADIR_DEFAULT);
}

const char *lainwm_datadir(void) {
  if (!resolved) resolve();
  return datadir;
}

const char *lainwm_default_menu(void) {
  snprintf(menu_path, sizeof menu_path, "%s/menu", lainwm_datadir());
  return menu_path;
}

const char *lainwm_default_style(void) {
  snprintf(style_path, sizeof style_path, "%s/styles/LainOS", lainwm_datadir());
  return style_path;
}

int lainwm_expand_path(const char *in, char *out, size_t n) {
  if (n == 0) return -1;
  const char *prefix = 0;
  const char *rest = in;

  if (in[0] == '~' && in[1] == '/') {
    prefix = getenv("HOME");
    rest = in + 1;
  } else if (!strncmp(in, "@DATADIR@", 9)) {
    prefix = lainwm_datadir();
    rest = in + 9;
  }
  if (!prefix) prefix = "";

  int w = snprintf(out, n, "%s%s", prefix, rest);
  if (w < 0 || (size_t) w >= n) { out[n - 1] = '\0'; return -1; }
  return 0;
}
