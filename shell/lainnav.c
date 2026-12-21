#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <strings.h>
#include <X11/keysym.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <dirent.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include "font5x7.h"
#include "pngmini.h"
#include <ctype.h>
#ifdef LAINNAV_WITH_BOOT
#include "boot_sequence.h"
#endif

#define W 320
#define H 240
#define SC 3
#define FPS 15
#define TW 64
#define TH 32
#define NLV 13
#define NSL 8
#define NC 13
#define NN (NLV * NSL)
#define RAD 10.0f
#define CAMZ (-4.5f)
#define LVH 3.8f
#define NWID 3.2f
#define NHGT 1.6f
#define DELTA (6.2831853f / NSL)
#define FOCAL0 235.0f

typedef struct { const char *prefix, *nome, *funcao; } Cat;
static const Cat cats[NC] = {
  { "Lda",  "DIARIO DA LAIN",             "ARQUIVOS DO USUARIO" },
  { "Tda",  "DIARIO DA TOUKO",            "ARQUIVOS ADMINISTRATIVOS" },
  { "Cou",  "SESSOES DE ACONSELHAMENTO",  "EXECUTAVEIS" },
  { "Dia",  "DIAGNOSTICOS",               "DOCUMENTOS" },
  { "TaK",  "GRAVACOES DE VOZ",           "MUSICA E AUDIO" },
  { "Dc1",  "VIDEOS ANIMADOS",            "VIDEOS" },
  { "Ekm",  "MEMORIAS DE KYOKO",          "ARMAZENAMENTO GERAL" },
  { "Ere",  "ENTREVISTAS",                "FOTOGRAFIAS E IMAGENS" },
  { "Eda",  "DADOS EXTRAS",               "CONFIGURACAO" },
  { "Sskn", "ATUALIZACOES DO REPRODUTOR", "RESERVADO / FUTURO" },
  { "GaTE", "APLICATIVOS DE REDE",        "AUXILIARES DE NAVEGACAO" },
  { "P2",   "PARTES DO POLYTAN",          "PERSONALIZACAO DO USUARIO" },
  { "Env",  "AVISOS",                     "NADA AQUI E OFICIAL" },
};

static int lvcat(int l) { return l == 0 ? 12 : l - 1; }
static const char *nomes[NC][NSL] = {
  { "DIARIO", "NOTAS", "CARTAS", "IDEIAS", "AGENDA", "CONTAT", "PROJET", "LISTAS" },
  { "SENHAS", "LOGS", "USUARI", "SERVIC", "AUDIT", "REDE", "BACKUP", "POLITI" },
  { "SHELL", "EDITOR", "RELOGI", "CALC", "NOTAS", "TERMIN", "ARQUIV", "MONITO" },
  { "LEIAME", "RELAT", "MANUAL", "TESE", "CARTA", "FICHA", "ATA", "LIVRO" },
  { "VOZ01", "FAIXA1", "AMBIEN", "DEMO", "RADIO", "LOOP", "SOM01", "MIX01" },
  { "ANIM01", "CLIPE", "ABERTU", "FILME1", "TRECHO", "GRAVAC", "AULA1", "VHS01" },
  { "MISC", "TEMP", "RESTOS", "CACHE", "LIXO", "ANEXOS", "ORFAOS", "TRIAGE" },
  { "FOTO01", "FOTO02", "ARTE", "SCAN01", "PRINT1", "ICONES", "PAPEL", "FUNDO1" },
  { "TEMA", "FONTES", "TECLAS", "CORES", "SOM", "IDIOMA", "REDE01", "TELA" },
  { "RESERV", "RESERV", "RESERV", "RESERV", "RESERV", "RESERV", "RESERV", "RESERV" },
  { "NAVEG", "CORREIO", "TRANSF", "CHAT", "NOTICI", "BUSCA", "FTP01", "PROXY" },
  { "ATALHO", "MACROS", "PERFIL", "COMAND", "GESTOS", "LAYOUT", "SNIPS", "SCRIPT" },
  { "OFICIAL", "VINCULO", "PROJETO", "TESTE", "ARTE", "CODIGO", "NOMES", "CICLO" },
};

static const char *aviso[NSL] = {
  "NADA AQUI E OFICIAL. PROTOTIPO INDEPENDENTE.",
  "SEM VINCULO COM CRIADORES OU DETENTORES.",
  "PROJETO DE FA, SEM FINS COMERCIAIS.",
  "OS ARQUIVOS DAQUI SAO EXEMPLOS DE TESTE.",
  "NENHUMA ARTE, SOM OU TEXTO DO JOGO ORIGINAL.",
  "CODIGO E TEXTURAS GERADOS AQUI, PROPRIOS.",
  "PREFIXOS E NOMES: HOMENAGEM, NAO MARCA.",
  "ENV E O 1O E O ULTIMO NIVEL. CONTINUE GIRANDO.",
};
enum { ST_OK, ST_LOCK, ST_RES, ST_EMPTY };
static const char *stname[4] = { "DISPONIVEL", "RESTRITO (ADMIN)", "RESERVADO", "VAZIO" };

typedef struct {
  char id[12];
  int cat, k, level, slot, status;
  int rel[4], nrel;
  char name[12];
  char full[64];
  char path[600];
  int isdir;
  long size;
  unsigned char tex[TW * TH];
} Node;
static Node nodes[NN];
static unsigned char solid[TW * TH], solidlt[TW * TH];

static void relate_idx(int a, int b) {
  if (nodes[a].nrel < 4) nodes[a].rel[nodes[a].nrel++] = b;
  if (nodes[b].nrel < 4) nodes[b].rel[nodes[b].nrel++] = a;
}

static int glyph(char c, int cx, int cy) {
  if (c >= 'a' && c <= 'z') c = (char) (c - 32);
  if (c < 32 || c > 95 || cx < 0 || cx > 4 || cy < 0 || cy > 6) return 0;
  return (FONT5[c - 32][cx] >> cy) & 1;
}
static void tex_text(unsigned char *t, int x, int y, const char *s, int v) {
  for (; *s; s++, x += 6)
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++)
        if (glyph(*s, cx, cy) && x + cx >= 0 && x + cx < TW && y + cy >= 0 && y + cy < TH)
          t[(y + cy) * TW + x + cx] = (unsigned char) v;
}
static int icon(int cat, int dx, int dy) {
  int ax = abs(dx), ay = abs(dy);
  float r = sqrtf((float) (dx * dx + dy * dy));
  switch (cat) {
  case 0:  return (r >= 4.5f && r <= 6) || r < 1.6f;
  case 1:  return (ax == 6 && ay <= 6) || (ay == 6 && ax <= 6) || (ax <= 1 && ay <= 3);
  case 2:  return dx == 3 - ay || dx == 2 - ay;
  case 3:  return ax + ay == 6;
  case 4:  return dy == (int) lroundf(3 * sinf(dx * 0.9f));
  case 5:  return dx >= -4 && dx <= 4 && ay <= (4 - dx) / 1.4f;
  case 6:  return ax <= 5 && (dy == -4 || dy == 0 || dy == 4);
  case 7:  return (ax == 6 && ay <= 4) || (ay == 4 && ax <= 6) || (dx == -3 && dy == -1) || (dy >= 1 && dy <= 3 && dx == dy + 1);
  case 8:  return ((dx == -4 || dx == 0 || dx == 4) && ay <= 5) || (ax - 0 <= 1 && 0) ||
                  (abs(dx + 4) <= 1 && dy == -2) || (abs(dx) <= 1 && dy == 2) || (abs(dx - 4) <= 1 && dy == -1);
  case 9:  return r >= 5.2f && r <= 6.2f && ((dx + dy) & 1) == 0;
  case 10: return (r >= 5 && r <= 6) || dx == 0 || dy == 0;
  case 11: return abs(ax - 3) <= 1 && abs(ay - 3) <= 1;
  case 13: return (dy >= -3 && dy <= 5 && ax <= 6 && (dy == -3 || dy == 5 || ax == 6)) || (dy == -5 && dx >= -6 && dx <= -1) || (dy == -4 && (dx == -6 || dx == -1));
  case 12: return ax + ay == 6 || (dx == 0 && dy >= -3 && dy <= 1) || (dx == 0 && dy == 3);
  }
  return 0;
}
static int xa0, xa_kind;
static void build_tex(Node *n) {
  unsigned char *t = n->tex;
  memset(t, 205, sizeof n->tex);
  for (int x = 0; x < TW; x++) for (int y = 0; y < TH; y++)
    if (x == 0 || y == 0 || x == TW - 1 || y == TH - 1) t[y * TW + x] = 30;
  for (int x = 1; x < TW - 1; x++) for (int y = 1; y < 11; y++) t[y * TW + x] = 38;
  tex_text(t, 4, 3, xa0 && xa_kind ? "JAN" : cats[n->cat].prefix, 236);

  for (int dy = -7; dy <= 7; dy++) for (int dx = -7; dx <= 7; dx++)
    if (icon(n->isdir ? 13 : n->cat, dx, dy)) t[(21 + dy) * TW + 11 + dx] = 34;
  tex_text(t, 22, 17, n->status == ST_EMPTY ? "VAZIO" : n->name, 34);
  if (n->status == ST_LOCK)
    for (int y = 11; y < TH - 1; y++) for (int x = 1; x < TW - 1; x++)
      if (((x + y) % 6) == 0) t[y * TW + x] = 90;
  if (n->status == ST_RES || n->status == ST_EMPTY)
    for (int y = 11; y < TH - 1; y++) for (int x = 1; x < TW - 1; x++)
      if (((x ^ y) & 1) == 0 && t[y * TW + x] > 100) t[y * TW + x] = 150;

  for (int i = 0; i < 3; i++) for (int j = 0; j < 3 - i; j++) {
    t[j * TW + i] = 0; t[j * TW + TW - 1 - i] = 0;
    t[(TH - 1 - j) * TW + i] = 0; t[(TH - 1 - j) * TW + TW - 1 - i] = 0;
  }
}

static char root[400];
static int demo;
static int pageof[NLV], levtotal[NLV];
static char sub[NLV][300];
static const char *opener = "xdg-open";

typedef struct { char name[256]; char path[620]; int isdir; long size; } Ent;
static Ent *ents; static int nents, capents;

static void ent_add(const char *dir, const char *name) {
  if (nents >= 4096) return;
  if (nents == capents) { capents = capents ? capents * 2 : 256; ents = realloc(ents, (size_t) capents * sizeof *ents); }
  Ent *e = &ents[nents];
  snprintf(e->name, sizeof e->name, "%s", name);
  snprintf(e->path, sizeof e->path, "%s/%s", dir, name);
  struct stat st;
  e->isdir = 0; e->size = 0;
  if (lstat(e->path, &st) == 0) { e->isdir = S_ISDIR(st.st_mode); e->size = (long) st.st_size; }
  nents++;
}
static int cmpent(const void *a, const void *b) {
  const Ent *x = a, *y = b;
  if (x->isdir != y->isdir) return y->isdir - x->isdir;
  return strcasecmp(x->name, y->name);
}

static int cat_dirs(int cat, int l, char out[2][700]) {
  const char *p = cats[cat].prefix;
  int n = 0;
  const char *e;
  if (cat == 9 || cat == 12) return 0;
  if (cat == 1) {
    e = getenv("LAINNAV_TDA");
    snprintf(out[n++], 700, "%s", e ? e : "/var/lib/lainrs/Tda");
  } else snprintf(out[n++], 700, "%s/%s", root, p);
  if (sub[l][0]) snprintf(out[0] + strlen(out[0]), 700 - strlen(out[0]), "/%s", sub[l]);
  else if (cat == 2) snprintf(out[n++], 700, "/usr/lib/lainrs/Cou");
  else if (cat == 8) snprintf(out[n++], 700, "/etc/lainrs/Eda");
  return n;
}

#define MAXNICK 256
static char nk_path[MAXNICK][620], nk_nick[MAXNICK][12];
static int nk_n;
static int nk_file(char *o, size_t n);
static void nk_load(void) {
  char f[700]; nk_n = 0;
  if (!nk_file(f, sizeof f)) return;
  FILE *fp = fopen(f, "r"); if (!fp) return;
  char ln[900];
  while (fgets(ln, sizeof ln, fp) && nk_n < MAXNICK) {
    char *b = strstr(ln, " | "); if (!b) continue;
    *b = 0; b += 3; b[strcspn(b, "\r\n")] = 0;
    if (!*b || !*ln) continue;
    snprintf(nk_path[nk_n], sizeof nk_path[0], "%s", ln); snprintf(nk_nick[nk_n], sizeof nk_nick[0], "%.7s", b); nk_n++;
  }
  fclose(fp);
}
static void nk_save(void) {
  char f[700]; if (!nk_file(f, sizeof f)) return;
  char dir[700]; snprintf(dir, sizeof dir, "%s", f); char *sl = strrchr(dir, '/'); if (sl) { *sl = 0; mkdir(dir, 0755); }
  FILE *fp = fopen(f, "w"); if (!fp) return;
  for (int i = 0; i < nk_n; i++) fprintf(fp, "%s | %s\n", nk_path[i], nk_nick[i]);
  fclose(fp);
}
static const char *nk_get(const char *path) {
  for (int i = 0; i < nk_n; i++) if (!strcmp(nk_path[i], path)) return nk_nick[i];
  return 0;
}
static void nk_set(const char *path, const char *nick) {
  int i; for (i = 0; i < nk_n; i++) if (!strcmp(nk_path[i], path)) break;
  if (!*nick) { if (i < nk_n) { for (; i < nk_n - 1; i++) { memcpy(nk_path[i], nk_path[i+1], sizeof nk_path[0]); memcpy(nk_nick[i], nk_nick[i+1], sizeof nk_nick[0]); } nk_n--; } }
  else { if (i == nk_n) { if (nk_n >= MAXNICK) return; nk_n++; snprintf(nk_path[i], sizeof nk_path[0], "%s", path); }
         snprintf(nk_nick[i], sizeof nk_nick[0], "%.7s", nick); }
  nk_save();
}
static void mkname(Node *n, const char *fn) {
  char st[64]; snprintf(st, sizeof st, "%s", fn);
  char *dot = strrchr(st, '.');
  if (dot && dot != st) *dot = 0;
  int j = 0;
  for (const char *c = st; *c && j < 7; c++) {
    char ch = (char) (*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
    n->name[j++] = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '-' || ch == '_' ? ch : '-';
  }
  n->name[j] = 0;
  snprintf(n->full, sizeof n->full, "%s", fn);
}

#define XA_LV 10
static int xa_back_lv, xa_back_sl;
static Display *gdpy; static Window grootw, gself;

#define MAXWIN 64
static struct { Window w; char title[96]; int iconic; } wl[MAXWIN];
static int nwl;
static void win_list_load(void) {
  nwl = 0;
  if (!gdpy) return;
  Atom a = XInternAtom(gdpy, "_NET_CLIENT_LIST", False), t; int f; unsigned long n, rest; unsigned char *data = 0;
  if (XGetWindowProperty(gdpy, grootw, a, 0, 1024, False, XA_WINDOW, &t, &f, &n, &rest, &data) != Success || !data) return;
  Window *ws = (Window *) data;
  Atom utf = XInternAtom(gdpy, "UTF8_STRING", False), nn = XInternAtom(gdpy, "_NET_WM_NAME", False), wst = XInternAtom(gdpy, "WM_STATE", False);
  for (unsigned long i = 0; i < n && nwl < MAXWIN; i++) {
    if (ws[i] == gself) continue;
    wl[nwl].w = ws[i]; wl[nwl].title[0] = 0; wl[nwl].iconic = 0;
    unsigned char *d2 = 0; Atom t2; int f2; unsigned long n2, r2;
    if (XGetWindowProperty(gdpy, ws[i], nn, 0, 64, False, utf, &t2, &f2, &n2, &r2, &d2) == Success && d2) { snprintf(wl[nwl].title, sizeof wl[0].title, "%s", (char *) d2); XFree(d2); d2 = 0; }
    if (!wl[nwl].title[0]) { char *nm = 0; if (XFetchName(gdpy, ws[i], &nm) && nm) { snprintf(wl[nwl].title, sizeof wl[0].title, "%s", nm); XFree(nm); } }
    if (!wl[nwl].title[0]) snprintf(wl[nwl].title, sizeof wl[0].title, "JANELA");
    if (XGetWindowProperty(gdpy, ws[i], wst, 0, 2, False, wst, &t2, &f2, &n2, &r2, &d2) == Success && d2) { if (n2 >= 1 && ((long *) d2)[0] == 3) wl[nwl].iconic = 1; XFree(d2); }
    nwl++;
  }
  XFree(data);
}
static int xa_dir(char *o, size_t n) {
  const char *h = getenv("HOME"); if (!h) return 0;
  snprintf(o, n, "%s/.xa0", h); return 1;
}
static void rescan_level(int l) {
  int cat = lvcat(l);
  nents = 0;
  int locked = 0;
  if (!demo && cat != 12 && cat != 9) {
    char dirs[2][700];
    int nd = cat_dirs(cat, l, dirs);
    for (int d = 0; d < nd; d++) {
      DIR *dp = opendir(dirs[d]);
      if (!dp) { if (d == 0 && cat == 1) locked = 1; continue; }
      struct dirent *de;
      while ((de = readdir(dp))) if (de->d_name[0] != '.') ent_add(dirs[d], de->d_name);
      closedir(dp);
    }
    qsort(ents, (size_t) nents, sizeof ents[0], cmpent);
  }
  int xl = xa0 && l == XA_LV;
  if (xl) {
    nents = 0; locked = 0;
    char dir[700]; if (xa_dir(dir, sizeof dir)) {
      if (sub[l][0]) snprintf(dir + strlen(dir), sizeof dir - strlen(dir), "/%s", sub[l]);
      DIR *dp = opendir(dir);
      if (dp) { struct dirent *de; while ((de = readdir(dp))) if (de->d_name[0] != '.') ent_add(dir, de->d_name); closedir(dp); }
      qsort(ents, (size_t) nents, sizeof ents[0], cmpent);
    }
  }
  if (xl && xa_kind == 1) {
    nents = 0; win_list_load();
    for (int i = 0; i < nwl; i++) {
      if (nents == capents) { capents = capents ? capents * 2 : 256; ents = realloc(ents, (size_t) capents * sizeof *ents); }
      Ent *e = &ents[nents++];
      snprintf(e->name, sizeof e->name, "%s", wl[i].title); snprintf(e->path, sizeof e->path, "win:%lu", (unsigned long) wl[i].w);
      e->isdir = 0; e->size = wl[i].iconic;
    }
  }
  int total = xl ? nents : demo || cat == 12 || cat == 9 ? NSL : nents;
  int pages = total > 0 ? (total + NSL - 1) / NSL : 1;
  if (pageof[l] >= pages) pageof[l] = pages - 1;
  if (pageof[l] < 0) pageof[l] = 0;
  levtotal[l] = total;
  for (int s = 0; s < NSL; s++) {
    Node *n = &nodes[l * NSL + s];
    int idx = pageof[l] * NSL + s;
    n->level = l; n->slot = s; n->cat = cat; n->k = s;
    n->nrel = 0; n->path[0] = 0; n->full[0] = 0; n->name[0] = 0; n->isdir = 0; n->size = 0;
    snprintf(n->id, sizeof n->id, "%s-%04d", cats[cat].prefix, (idx + 1) % 10000);
    if (xl) {
      snprintf(n->id, sizeof n->id, "%s-%04d", xa_kind ? "JAN" : "XA0", (idx + 1) % 10000);
      n->cat = 6;
      if (idx < nents) { n->status = ST_OK; mkname(n, ents[idx].name); snprintf(n->path, sizeof n->path, "%s", ents[idx].path); n->isdir = ents[idx].isdir; n->size = ents[idx].size;
        { const char *nk = nk_get(n->path); if (nk) for (int q = 0; (n->name[q] = (char) (nk[q] >= 'a' && nk[q] <= 'z' ? nk[q] - 32 : nk[q])); q++); } }
      else n->status = ST_EMPTY;
    }
    else if (cat == 12) { n->status = ST_OK; mkname(n, nomes[12][s]); snprintf(n->full, sizeof n->full, "%s", aviso[s]); }
    else if (cat == 9) { n->status = ST_RES; mkname(n, "RESERV"); }
    else if (demo) { n->status = cat == 1 ? ST_LOCK : ST_OK; mkname(n, nomes[cat][s]); }
    else if (locked) { n->status = ST_LOCK; mkname(n, "RESTRI"); }
    else if (idx < nents) {
      n->status = ST_OK; mkname(n, ents[idx].name);
      snprintf(n->path, sizeof n->path, "%s", ents[idx].path);
      { const char *nk = nk_get(n->path); if (nk) for (int q = 0; (n->name[q] = (char) (nk[q] >= 'a' && nk[q] <= 'z' ? nk[q] - 32 : nk[q])); q++); }
      n->isdir = ents[idx].isdir; n->size = ents[idx].size;
    } else n->status = ST_EMPTY;
    build_tex(n);
  }
}

static void rescan_rel(void) {
  for (int i = 0; i < NN; i++) nodes[i].nrel = 0;
  for (int i = 0; i < NN; i++) for (int j = i + 1; j < NN; j++) {
    const Node *a = &nodes[i], *b = &nodes[j];
    if (a->cat == 12 || b->cat == 12 || a->cat == b->cat) continue;
    if (a->status != ST_OK || b->status != ST_OK || !a->name[0] || strcmp(a->name, b->name)) continue;
    relate_idx(i, j);
  }
}
static void rescan_all(void) { for (int l = 0; l < NLV; l++) rescan_level(l); rescan_rel(); }

static void load_config(void) {
  char path[600];
  const char *c = getenv("LAINNAV_CONFIG"), *x = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
  if (c) snprintf(path, sizeof path, "%s", c);
  else if (x && *x) snprintf(path, sizeof path, "%s/lainnav/config", x);
  else if (h) snprintf(path, sizeof path, "%s/.config/lainnav/config", h);
  else return;
  FILE *f = fopen(path, "r");
  if (!f) return;
  static const char *keys[] = { "wired", "term", "open", "reboot", "poweroff", "quit", "root", "tda", "scale", "rootterm", "guest", "key_janelas", "key_minimizar", "key_panico", "key_fechar", "intro", 0 };
  char line[1024];
  while (fgets(line, sizeof line, f)) {
    char *p = line, *eq;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '#' || *p == '\n' || !(eq = strchr(p, '='))) continue;
    *eq = 0;
    char *k = p, *v = eq + 1;
    for (char *e = k + strlen(k); e > k && (e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;
    while (*v == ' ' || *v == '\t') v++;
    size_t L = strlen(v);
    while (L && (v[L - 1] == '\n' || v[L - 1] == '\r' || v[L - 1] == ' ')) v[--L] = 0;
    if (L >= 2 && (v[0] == '"' || v[0] == '\'') && v[L - 1] == v[0]) { v[L - 1] = 0; v++; }
    for (int i = 0; keys[i]; i++) if (!strcmp(k, keys[i])) {
      char name[40] = "LAINNAV_";
      for (char *q = name + 8, *r = k; (*q = (char) (*r >= 'a' && *r <= 'z' ? *r - 32 : *r)); q++, r++) ;
      setenv(name, v, 0);
    }
  }
  fclose(f);
}
static void init_data(void) {
  load_config();
  memset(solid, 26, sizeof solid); memset(solidlt, 175, sizeof solidlt);
  if (!root[0]) { const char *h = getenv("LAINNAV_ROOT"); if (!h) h = getenv("HOME"); snprintf(root, sizeof root, "%s", h ? h : "."); }
  if (getenv("LAINNAV_OPEN")) opener = getenv("LAINNAV_OPEN");
  rescan_all();
}

static int do_init(void) {
  for (int c = 0; c < 12; c++) {
    if (c == 1) { printf("Tda: %s (sistema; crie como admin: root:lainadm, 0700)\n", "/var/lib/lainrs/Tda"); continue; }
    char p[700]; snprintf(p, sizeof p, "%s/%s", root, cats[c].prefix);
    mkdir(p, c == 0 ? 0700 : 0755);
    if (c == 9) { strncat(p, "/.reservado", sizeof p - strlen(p) - 1); FILE *f = fopen(p, "w"); if (f) { fputs("RESERVADO\n", f); fclose(f); } }
    printf("%s\n", p);
  }
  return 0;
}

static float gbuf[W * H];
static unsigned char rgb[W * H * 3];
static float camy, focal = FOCAL0;

typedef struct { float x, y, z; } V3;

static int proj(V3 p, float *sx, float *sy, float *z) {
  float zz = p.z - CAMZ;
  if (zz < 0.8f) return 0;
  *sx = W / 2 + focal * p.x / zz;
  *sy = H / 2 - 14 - focal * (p.y - camy) / zz;
  *z = zz;
  return 1;
}
static float fog(float z) {
  float f = 1.15f - (z - 5.0f) / 24.0f;
  return f < 0.18f ? 0.18f : f > 1 ? 1 : f;
}
static void put(int x, int y, float g) {
  if (x >= 0 && x < W && y >= 0 && y < H) gbuf[y * W + x] = g;
}
static void line(float x0, float y0, float x1, float y1, float g) {
  int ax = (int) floorf(x0 + .5f), ay = (int) floorf(y0 + .5f);
  int bx = (int) floorf(x1 + .5f), by = (int) floorf(y1 + .5f);
  if (abs(bx - ax) > 2000 || abs(by - ay) > 2000) return;
  int dx = abs(bx - ax), dy = -abs(by - ay), sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1;
  int e = dx + dy;
  for (;;) {
    put(ax, ay, g);
    if (ax == bx && ay == by) break;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; ax += sx; }
    if (e2 <= dx) { e += dx; ay += sy; }
  }
}
static void wline(V3 a, V3 b, float g) {
  float x0, y0, z0, x1, y1, z1;
  if (!proj(a, &x0, &y0, &z0) || !proj(b, &x1, &y1, &z1)) return;
  line(x0, y0, x1, y1, g * fog((z0 + z1) * .5f));
}

static void tri(const unsigned char *tx, int inv, float shade,
                float x0, float y0, float u0, float v0,
                float x1, float y1, float u1, float v1,
                float x2, float y2, float u2, float v2) {
  x0 = floorf(x0 + .5f); y0 = floorf(y0 + .5f); x1 = floorf(x1 + .5f);
  y1 = floorf(y1 + .5f); x2 = floorf(x2 + .5f); y2 = floorf(y2 + .5f);
  float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  if (fabsf(area) < 0.5f) return;
  int minx = (int) fminf(x0, fminf(x1, x2)), maxx = (int) fmaxf(x0, fmaxf(x1, x2));
  int miny = (int) fminf(y0, fminf(y1, y2)), maxy = (int) fmaxf(y0, fmaxf(y1, y2));
  if (minx < 0) minx = 0;
  if (miny < 0) miny = 0;
  if (maxx > W - 1) maxx = W - 1;
  if (maxy > H - 1) maxy = H - 1;
  for (int y = miny; y <= maxy; y++)
    for (int x = minx; x <= maxx; x++) {
      float px = x + .5f, py = y + .5f;
      float w0 = ((x1 - px) * (y2 - py) - (x2 - px) * (y1 - py)) / area;
      float w1 = ((x2 - px) * (y0 - py) - (x0 - px) * (y2 - py)) / area;
      float w2 = 1 - w0 - w1;
      if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
      int iu = (int) (w0 * u0 + w1 * u1 + w2 * u2), iv = (int) (w0 * v0 + w1 * v1 + w2 * v2);
      if (iu < 0) iu = 0;
      if (iu > TW - 1) iu = TW - 1;
      if (iv < 0) iv = 0;
      if (iv > TH - 1) iv = TH - 1;
      int v = tx[iv * TW + iu];
      if (!v) continue;
      if (inv) v = 255 - v;
      gbuf[y * W + x] = v * shade;
    }
}
static int quad(const unsigned char *tx, int inv, float shade, V3 c[4], float sxy[8]) {
  float z[4];
  for (int i = 0; i < 4; i++) if (!proj(c[i], &sxy[2 * i], &sxy[2 * i + 1], &z[i])) return 0;
  tri(tx, inv, shade, sxy[0], sxy[1], 0, 0, sxy[2], sxy[3], TW, 0, sxy[4], sxy[5], TW, TH);
  tri(tx, inv, shade, sxy[0], sxy[1], 0, 0, sxy[4], sxy[5], TW, TH, sxy[6], sxy[7], 0, TH);
  return 1;
}

typedef struct { int idx; float z; } Ord;
static int cmpz(const void *a, const void *b) {
  float d = ((const Ord *) b)->z - ((const Ord *) a)->z;
  return d > 0 ? 1 : d < 0 ? -1 : 0;
}

static float rot, rotv, camv;
static float cam_t;
static int sel_level, sel_slot;
static float tsec;
static float rot_t_cur;
static float selk[NN], phi[NN], phv[NN];

typedef struct { float x0, y0, x1, y1; int i, vo; } Hit;
static Hit hits[NN * 3];
static int nhits, hov_i = -1, hov_vo;

static float level_off(int l) { return ((l & 1) ? -1.0f : 1.0f) * tsec * (0.11f + 0.035f * l); }
static float node_ang(int i) {
  const Node *n = &nodes[i];
  return n->slot * DELTA + level_off(n->level) + 0.05f * sinf(tsec * 0.6f + i * 1.7f);
}
static float node_spin(int i) { return (i & 1 ? -1.0f : 1.0f) * (0.55f + 0.22f * (i % 4)); }
static V3 node_pos(int i, int voff, float ks) {
  float th = node_ang(i) + rot, r = RAD - 1.5f * ks + 0.25f * sinf(tsec * 0.5f + i);
  V3 p = { r * sinf(th), (nodes[i].level + voff * NLV) * LVH + 0.22f * sinf(tsec * 0.9f + i * 0.9f), r * cosf(th) };
  return p;
}
static void ring(float y, float r, float off, int seg, float g) {
  for (int i = 0; i < seg; i++) {
    float a0 = off + i * 6.2831853f / seg, a1 = off + (i + 1) * 6.2831853f / seg;
    V3 p = { r * sinf(a0), y, r * cosf(a0) }, q = { r * sinf(a1), y, r * cosf(a1) };
    wline(p, q, g);
  }
}

static void brackets(float minx, float miny, float maxx, float maxy, float g) {
  minx -= 4; miny -= 4; maxx += 4; maxy += 4;
  float L = 7;
  line(minx, miny, minx + L, miny, g); line(minx, miny, minx, miny + L, g);
  line(maxx, miny, maxx - L, miny, g); line(maxx, miny, maxx, miny + L, g);
  line(minx, maxy, minx + L, maxy, g); line(minx, maxy, minx, maxy - L, g);
  line(maxx, maxy, maxx - L, maxy, g); line(maxx, maxy, maxx, maxy - L, g);
}

static const int FAX[6][2] = { { 2, -1 }, { 2, 1 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { 1, -1 } };
static const int FCO[6][4][3] = {
  { { -1, 1, -1 }, { 1, 1, -1 }, { 1, -1, -1 }, { -1, -1, -1 } },
  { { 1, 1, 1 }, { -1, 1, 1 }, { -1, -1, 1 }, { 1, -1, 1 } },
  { { 1, 1, -1 }, { 1, 1, 1 }, { 1, -1, 1 }, { 1, -1, -1 } },
  { { -1, 1, 1 }, { -1, 1, -1 }, { -1, -1, -1 }, { -1, -1, 1 } },
  { { -1, 1, -1 }, { 1, 1, -1 }, { 1, 1, 1 }, { -1, 1, 1 } },
  { { -1, -1, 1 }, { 1, -1, 1 }, { 1, -1, -1 }, { -1, -1, -1 } },
};

static V3 vadd(V3 a, V3 b, float k) { V3 r = { a.x + b.x * k, a.y + b.y * k, a.z + b.z * k }; return r; }
static V3 vmul(V3 a, float k) { V3 r = { a.x * k, a.y * k, a.z * k }; return r; }

static int draw_block(int i, int voff, int isel, float *cx, float *cy, float bb[4]) {
  const Node *n = &nodes[i];
  float ks = isel ? selk[i] : 0;
  V3 C = node_pos(i, voff, ks);
  float th = node_ang(i) + rot, cs, sn;
  V3 T = { cosf(th), 0, -sinf(th) }, R = { sinf(th), 0, cosf(th) }, Y = { 0, 1, 0 };
  float ph = isel ? phi[i] : phi[i];
  cs = cosf(ph); sn = sinf(ph);
  V3 T1 = vadd(vmul(T, cs), R, sn), R1 = vadd(vmul(R, cs), T, -sn);
  float psi = 0.32f * sinf(tsec * 0.8f + i * 2.1f) * (1 - ks);
  cs = cosf(psi); sn = sinf(psi);
  V3 Y2 = vadd(vmul(Y, cs), R1, sn), R2 = vadd(vmul(R1, cs), Y, -sn);
  V3 ax[3] = { T1, Y2, R2 };
  float hs[3] = { NWID / 2, NHGT / 2, 0.55f };
  V3 cam = { 0, camy, CAMZ };
  V3 L = { -0.42f, 0.78f, -0.46f };
  float sx, sy, zc;
  if (!proj(C, &sx, &sy, &zc)) return 0;
  *cx = sx; *cy = sy;
  bb[0] = bb[1] = 1e9f; bb[2] = bb[3] = -1e9f;
  Ord fo[6]; int nf = 0;
  for (int f = 0; f < 6; f++) {
    V3 nrm = vmul(ax[FAX[f][0]], (float) FAX[f][1]);
    V3 fc = vadd(C, nrm, hs[FAX[f][0]]);
    V3 v = { cam.x - fc.x, cam.y - fc.y, cam.z - fc.z };
    if (nrm.x * v.x + nrm.y * v.y + nrm.z * v.z <= 0) continue;
    float a, b, z;
    if (!proj(fc, &a, &b, &z)) continue;
    fo[nf].idx = f; fo[nf].z = z; nf++;
  }
  qsort(fo, (size_t) nf, sizeof fo[0], cmpz);
  for (int o = 0; o < nf; o++) {
    int f = fo[o].idx;
    V3 nrm = vmul(ax[FAX[f][0]], (float) FAX[f][1]);
    float lam = nrm.x * L.x + nrm.y * L.y + nrm.z * L.z;
    float sh = (0.30f + 0.70f * (lam > 0 ? lam : 0)) * fog(fo[o].z) * (isel ? 1.15f : 1.0f);
    V3 c[4]; float s8[8];
    for (int k = 0; k < 4; k++) {
      V3 p = C;
      for (int q = 0; q < 3; q++) p = vadd(p, ax[q], FCO[f][k][q] * hs[q]);
      c[k] = p;
    }
    if (f < 2) quad(n->tex, isel, isel ? 1.0f : sh * 1.1f, c, s8);
    else quad(solidlt, 0, sh, c, s8);
    for (int k = 0; k < 4; k++) {
      wline(c[k], c[(k + 1) & 3], (isel ? 255 : 110) * fog(fo[o].z));
      if (s8[2 * k] < bb[0]) bb[0] = s8[2 * k];
      if (s8[2 * k] > bb[2]) bb[2] = s8[2 * k];
      if (s8[2 * k + 1] < bb[1]) bb[1] = s8[2 * k + 1];
      if (s8[2 * k + 1] > bb[3]) bb[3] = s8[2 * k + 1];
    }
  }
  return nf > 0;
}

static void render_scene(void) {

  for (int y = 0; y < H; y++) {
    float g = 10 + 14 * (1 - fabsf(y - H / 2) / (H / 2.0f));
    for (int x = 0; x < W; x++) gbuf[y * W + x] = g;
  }
  float ylo = -NHGT / 2 - 0.45f;

  for (int l = -1; l <= NLV; l++) {
    if (xa0 && l != XA_LV) continue;
    float y = l * LVH + ylo;
    if (fabsf(y - camy) > 3.2f * LVH) continue;
    ring(y, RAD, 0, 96, 120);
    ring(y, RAD - 0.35f, 0, 96, 60);
    ring(y, 2.6f, rot * 0.5f, 6, 150);
    ring(y, 0.8f, -rot, 6, 190);
    ring(y + NHGT + 0.9f, RAD, 0, 96, 55);
  }
  for (int sI = 0; sI < NSL; sI++) {
    float th = (sI - 0.5f) * DELTA + rot;
    V3 a = { RAD * sinf(th), ylo - LVH, RAD * cosf(th) };
    V3 b = { RAD * sinf(th), NLV * LVH + NHGT + 0.45f, RAD * cosf(th) };
    wline(a, b, sI % 2 == 0 ? 190 : 70);
  }
  for (int i = 0; i < 6; i++) {
    float a = -rot + i * 1.0471976f;
    V3 p = { 0.8f * sinf(a), ylo - LVH, 0.8f * cosf(a) };
    V3 q = { 0.8f * sinf(a), NLV * LVH + NHGT + 1.5f, 0.8f * cosf(a) };
    wline(p, q, 200);
  }

  int cur = sel_level * NSL + sel_slot;
  int vsel = (int) floorf(cam_t / LVH + .5f);

  static Ord ord[NN * 3];
  int no = 0;
  nhits = 0;
  for (int i = 0; i < NN; i++)
    for (int vo = -1; vo <= 1; vo++) {
      float sx, sy, z;
      if (xa0 && (nodes[i].level != XA_LV || vo)) continue;
      V3 p = node_pos(i, vo, 0);
      if (fabsf(p.y - camy) > 2.6f * LVH) continue;
      if (!proj(p, &sx, &sy, &z)) continue;
      ord[no].idx = i * 3 + vo + 1; ord[no].z = z; no++;
    }
  qsort(ord, (size_t) no, sizeof ord[0], cmpz);
  static float cent[NN][3]; memset(cent, 0, sizeof cent);
  for (int o = 0; o < no; o++) {
    int i = ord[o].idx / 3, vo = ord[o].idx % 3 - 1;
    int isel = i == cur && nodes[i].level + vo * NLV == vsel;
    float bb[4], cx, cy;
    if (!draw_block(i, vo, isel, &cx, &cy, bb)) continue;
    if (isel || !cent[i][2]) { cent[i][0] = cx; cent[i][1] = cy; cent[i][2] = 1; }
    hits[nhits].x0 = bb[0]; hits[nhits].y0 = bb[1]; hits[nhits].x1 = bb[2]; hits[nhits].y1 = bb[3];
    hits[nhits].i = i; hits[nhits].vo = vo; nhits++;
    if (isel) brackets(bb[0], bb[1], bb[2], bb[3], 255 * (0.65f + 0.35f * sinf(tsec * 5)));
    else if (i == hov_i && vo == hov_vo) brackets(bb[0], bb[1], bb[2], bb[3], 120);
  }

  if (cent[cur][2])
    for (int r = 0; r < nodes[cur].nrel; r++) {
      int o = nodes[cur].rel[r];
      if (!cent[o][2]) continue;
      float x0 = cent[cur][0], y0 = cent[cur][1], x1 = cent[o][0], y1 = cent[o][1];
      int steps = (int) fmaxf(fabsf(x1 - x0), fabsf(y1 - y0));
      for (int i = 0; i < steps; i += 1)
        if ((i / 3) % 2 == 0) put((int) (x0 + (x1 - x0) * i / steps), (int) (y0 + (y1 - y0) * i / steps), 230);
      float rx = x1, ry = y1;
      for (int d = -3; d <= 3; d++) { put((int) rx + d, (int) ry - 12, 235); put((int) rx + d, (int) ry + 12, 235); }
    }
}

static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static void dither(void) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float g = gbuf[y * W + x];
      if (g < 0) g = 0;
      if (g > 255) g = 255;
      int lvl = (int) (g * 7.0f / 255.0f + (bayer[y & 3][x & 3] + 0.5f) / 16.0f);
      if (lvl > 7) lvl = 7;
      int o = lvl * 255 / 7;
      unsigned char *p = &rgb[(y * W + x) * 3];
      p[0] = (unsigned char) (o * 0.94f);
      p[1] = (unsigned char) (o * 0.97f);
      p[2] = (unsigned char) (o * 1.0f > 255 ? 255 : o);
    }
}

static unsigned xh(unsigned a) { a ^= a >> 16; a *= 0x7feb352dU; a ^= a >> 15; a *= 0x846ca68bU; a ^= a >> 16; return a; }
static void glitch(void) {
  unsigned fr = (unsigned) (tsec * 8.0f);
  static unsigned char row[W * 3];
  for (int y = 12; y < H - 46; y++) {
    unsigned h = xh(fr * 977u + (unsigned) (y >> 2) * 131u);
    if ((h & 15) < 2) {
      int sh = (int) ((h >> 8) % 41) - 20;
      unsigned char *r0 = &rgb[y * W * 3];
      memcpy(row, r0, sizeof row);
      for (int x = 0; x < W; x++) { int sx = ((x + sh) % W + W) % W; memcpy(r0 + x * 3, row + sx * 3, 3); }
    }
    if ((xh(fr * 31u + (unsigned) y * 7u) & 63) == 0)
      for (int x = 0; x < W; x++) { unsigned char *q = &rgb[(y * W + x) * 3]; q[0] = q[1] = q[2] = (unsigned char) (((x ^ (int) fr) & 1) ? 235 : 20); }
  }
  for (int k = 0; k < 14; k++) {
    unsigned h = xh(fr * 7919u + (unsigned) k * 104729u);
    int bx = (int) (h % (W - 24)), by = 14 + (int) ((h >> 9) % (H - 70)), bw = 4 + (int) ((h >> 18) % 20), bh = 1 + (int) ((h >> 24) % 5);
    for (int y = by; y < by + bh; y++) for (int x = bx; x < bx + bw; x++) {
      unsigned char *q = &rgb[(y * W + x) * 3]; unsigned v = xh((unsigned) (x * 73 + y * 179) + fr) & 7;
      q[0] = q[1] = q[2] = (unsigned char) (v < 3 ? 15 : v < 6 ? 110 : 230);
    }
  }
}
static void box(int x0, int y0, int x1, int y1, int g) {
  for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++)
    if (x >= 0 && x < W && y >= 0 && y < H) {
      unsigned char *p = &rgb[(y * W + x) * 3];
      p[0] = (unsigned char) (g * .94f); p[1] = (unsigned char) (g * .97f); p[2] = (unsigned char) g;
    }
}
static void htext(int x, int y, const char *s, int g) {
  for (; *s; s++, x += 6)
    for (int cx = 0; cx < 5; cx++) for (int cy = 0; cy < 7; cy++)
      if (glyph(*s, cx, cy)) box(x + cx, y + cy, x + cx + 1, y + cy + 1, g);
}
static char msg[96];
static float msg_t;

static void hud(void) {
  Node *n = &nodes[sel_level * NSL + sel_slot];
  char buf[96];
  box(0, 0, W, 11, 14);
  box(0, 11, W, 12, 120);
  htext(5, 2, xa0 ? (xa_kind ? "LAINWM  //  JANELAS" : "LAINWM  //  ???") : "LAINWM  //  NAVI", 200);
  if (xa0) snprintf(buf, sizeof buf, xa_kind ? "JANELAS ABERTAS" : "XA0  ARQUIVOS OCULTOS");
  else snprintf(buf, sizeof buf, "NIVEL %02d/%02d  %s", sel_level, NLV - 1, cats[lvcat(sel_level)].prefix);
  if (sub[sel_level][0]) { int L = (int) strlen(sub[sel_level]); snprintf(buf + strlen(buf), 40, "/%s", sub[sel_level] + (L > 14 ? L - 14 : 0)); }
  htext(W - 6 - 6 * (int) strlen(buf), 2, buf, 235);

  for (int l = 0; l < NLV && !xa0; l++) {
    int y = 184 - l * 11;
    box(5, y, 15, y + 8, l == sel_level ? 235 : 30);
    box(6, y + 1, 14, y + 7, l == sel_level ? 235 : (l == 0 ? 110 : 60));
    if (l == sel_level) box(7, y + 2, 13, y + 6, 14);
  }

  box(4, H - 45, W - 4, H - 3, 12);
  box(4, H - 45, W - 4, H - 44, 190);
  box(4, H - 4, W - 4, H - 3, 190);
  snprintf(buf, sizeof buf, "%s   %s", n->id, xa0 ? (xa_kind ? "ESCOLHA UMA JANELA" : "ARMAZENAMENTO OCULTO") : cats[n->cat].nome);
  htext(8, H - 41, buf, 240);
  { int pg = (levtotal[sel_level] + NSL - 1) / NSL; if (pg > 1) { char pb[24]; snprintf(pb, sizeof pb, "PAG %d/%d", pageof[sel_level] + 1, pg); htext(W - 8 - 6 * (int) strlen(pb), H - 41, pb, 200); } }
  if (n->cat == 12) snprintf(buf, sizeof buf, "%s", aviso[n->k]);
  else if (xa0 && xa_kind && n->status == ST_EMPTY) snprintf(buf, sizeof buf, "-- SEM JANELA --");
  else if (xa0 && xa_kind) snprintf(buf, sizeof buf, "%.28s   %s", n->full, n->size ? "MINIMIZADA" : "ABERTA");
  else if (xa0 && n->status == ST_EMPTY) snprintf(buf, sizeof buf, "-- VAZIO --   COLOQUE ARQUIVOS EM ~/.XA0");
  else if (n->status == ST_EMPTY) snprintf(buf, sizeof buf, "-- VAZIO --   %s", cats[n->cat].funcao);
  else if (n->status == ST_RES || n->status == ST_LOCK || demo) snprintf(buf, sizeof buf, "%s   %s", n->name, cats[n->cat].funcao);
  else if (n->isdir) snprintf(buf, sizeof buf, "%.34s   PASTA", n->full);
  else if (n->size >= 1048576) snprintf(buf, sizeof buf, "%.34s   %ld MB", n->full, n->size >> 20);
  else snprintf(buf, sizeof buf, "%.34s   %ld KB", n->full, (n->size + 1023) >> 10);
  htext(8, H - 32, buf, n->cat == 12 ? 235 : 190);
  snprintf(buf, sizeof buf, "ESTADO: %s", stname[n->status]);
  htext(8, H - 23, buf, n->status == ST_OK ? 200 : 140);
  if (n->nrel) {
    snprintf(buf, sizeof buf, "REL:");
    htext(W - 4 - 6 * 28, H - 23, buf, 140);
    int x = W - 4 - 6 * 23;
    for (int i = 0; i < n->nrel && i < 2; i++) { htext(x, H - 23, nodes[n->rel[i]].id, 220); x += 6 * 10; }
  }
  htext(8, H - 13, xa0 ? (xa_kind ? "ENTER RESTAURA  ESC VOLTA" : "ENTER ABRE BS VOLTA N NOME ALT+A SAI") : "ENTER ABRE BS VOLTA N NOME C COMANDO F1 F2", 110);
  if (msg_t > 0) {
    int w = 6 * (int) strlen(msg) + 10;
    box(W / 2 - w / 2, 22, W / 2 + w / 2, 36, 235);
    htext(W / 2 - w / 2 + 5, 26, msg, 14);
  }
}

static void spring(float *x, float *v, float t, float dt, float k) {
  float c = 2 * sqrtf(k);
  *v += (k * (t - *x) - c * (*v)) * dt;
  *x += *v * dt;
}
static void chase(void) {
  float t = -node_ang(sel_level * NSL + sel_slot);
  while (t - rot > 3.14159265f) t -= 6.2831853f;
  while (t - rot < -3.14159265f) t += 6.2831853f;
  rot_t_cur = t;
}
static void step(float dt) {
  tsec += dt;
  int cur = sel_level * NSL + sel_slot;
  chase();
  spring(&rot, &rotv, rot_t_cur, dt, 42);
  spring(&camy, &camv, cam_t + 0.06f * sinf(tsec * 0.9f), dt, 30);
  if (cam_t >= NLV * LVH - 0.01f && fabsf(camy - cam_t) < 0.25f) { camy -= NLV * LVH; cam_t -= NLV * LVH; }
  if (cam_t < -0.01f && fabsf(camy - cam_t) < 0.25f) { camy += NLV * LVH; cam_t += NLV * LVH; }
  focal = FOCAL0 + fminf(fabsf(camv) * 3.5f, 28) + fminf(fabsf(rotv - 0) * 2, 14);
  for (int i = 0; i < NN; i++) {
    float want = i == cur ? 1.0f : 0.0f, k = dt * 7; if (k > 1) k = 1;
    selk[i] += (want - selk[i]) * k;
    if (i == cur) {
      float tg = floorf(phi[i] / 6.2831853f + .5f) * 6.2831853f + 0.38f * sinf(tsec * 1.2f);
      spring(&phi[i], &phv[i], tg, dt, 16);
    } else { phi[i] += node_spin(i) * dt; phv[i] = 0; }
  }
  if (msg_t > 0) msg_t -= dt;
}
static void goto_node(int level, int slot) {
  sel_slot = slot; sel_level = level; cam_t = level * LVH;
}

typedef struct { pid_t pid; struct timeval t0; char label[40]; } Watch;
static Watch watches[8];
static int nwatch;
static char logpath[400];
static int log_open(const char *label, const char *cmd) {
  const char *x = getenv("XDG_CACHE_HOME"), *h = getenv("HOME");
  char dir[360];
  if (x && *x) snprintf(dir, sizeof dir, "%s/lainnav", x); else if (h) snprintf(dir, sizeof dir, "%s/.cache/lainnav", h); else return -1;
  for (char *p = dir + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(dir, 0755); *p = '/'; }
  mkdir(dir, 0755);
  snprintf(logpath, sizeof logpath, "%s/last.log", dir);
  int fd = open(logpath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd >= 0) { char b[700]; int n = snprintf(b, sizeof b, "$ %s   (%s)\n", cmd, label); if (n > 0) (void) !write(fd, b, (size_t) (n < (int) sizeof b ? n : (int) sizeof b - 1)); }
  return fd;
}
static void watch_add(pid_t pid, const char *label) {
  if (nwatch == 8) { memmove(watches, watches + 1, 7 * sizeof watches[0]); nwatch = 7; }
  watches[nwatch].pid = pid; gettimeofday(&watches[nwatch].t0, 0);
  snprintf(watches[nwatch].label, sizeof watches[0].label, "%s", label);
  nwatch++;
}
static void watch_reap(void) {
  int st; pid_t p;
  while ((p = waitpid(-1, &st, WNOHANG)) > 0) {
    int w = -1;
    for (int i = 0; i < nwatch; i++) if (watches[i].pid == p) w = i;
    if (w < 0) continue;
    struct timeval now; gettimeofday(&now, 0);
    float el = (now.tv_sec - watches[w].t0.tv_sec) + (now.tv_usec - watches[w].t0.tv_usec) / 1e6f;
    int bad = WIFSIGNALED(st) || (WIFEXITED(st) && WEXITSTATUS(st) != 0);
    if (bad && el < 15.0f) {
      char last[160] = "";
      FILE *f = fopen(logpath, "r");
      if (f) {
        char line[300];
        fgets(line, sizeof line, f);
        while (fgets(line, sizeof line, f)) { size_t L = strlen(line); while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0; if (L) snprintf(last, sizeof last, "%s", line); }
        fclose(f);
      }
      char clean[48]; size_t j = 0;
      const char *shown = last;
      if (shown[0] == '[') { const char *e = strstr(shown, "] "); if (e && e[2]) shown = e + 2; }
      for (const char *c = shown; *c && j < 36; c++) { char ch = (char) (*c >= 'a' && *c <= 'z' ? *c - 32 : *c); clean[j++] = (ch >= 32 && ch < 96) ? ch : ' '; }
      clean[j] = 0;
      snprintf(msg, sizeof msg, "FALHOU %d: %s", WIFEXITED(st) ? WEXITSTATUS(st) : 128 + WTERMSIG(st), clean[0] ? clean : watches[w].label);
      msg_t = 6.0f;
    }
    memmove(watches + w, watches + w + 1, (size_t) (nwatch - w - 1) * sizeof watches[0]); nwatch--;
  }
}
static void child_io(int logfd) {

  signal(SIGPIPE, SIG_DFL); signal(SIGHUP, SIG_DFL); signal(SIGCHLD, SIG_DFL); signal(SIGINT, SIG_DFL); signal(SIGTERM, SIG_DFL);
  { sigset_t all; sigemptyset(&all); sigprocmask(SIG_SETMASK, &all, 0); }
  setsid();
  int fd = open("/dev/null", O_RDWR);
  if (fd >= 0) { dup2(fd, 0); dup2(fd, 1); dup2(fd, 2); }
  if (logfd >= 0) { dup2(logfd, 1); dup2(logfd, 2); }
}

static void spawn_open(const Node *n) {
  struct stat st;
  int exec_it = n->cat == 2 && stat(n->path, &st) == 0 && S_ISREG(st.st_mode) && access(n->path, X_OK) == 0;
  int lfd = log_open(n->id, n->path);
  pid_t pid = fork();
  if (pid != 0) { if (lfd >= 0) close(lfd); if (pid > 0) watch_add(pid, n->name); return; }
  child_io(lfd);
  if (exec_it) execl(n->path, n->path, (char *) NULL);
  else execlp(opener, opener, n->path, (char *) NULL);
  _exit(127);
}
static void run_cmd(const char *cmd);

static int cmd_read(const char *path, char *out, size_t n) {
  FILE *f = fopen(path, "r"); if (!f) return 0;
  char ln[400]; out[0] = 0;
  while (fgets(ln, sizeof ln, f)) {
    ln[strcspn(ln, "\r\n")] = 0;
    char *q = ln; while (*q == ' ' || *q == '\t') q++;
    if (*q && *q != '#') { snprintf(out, n, "%s", q); break; }
  }
  fclose(f); return out[0] != 0;
}
static int is_cmdfile(const Node *n) { size_t L = strlen(n->full); return !n->isdir && L > 4 && !strcmp(n->full + L - 4, ".cmd"); }
static void xa0_toggle_kind(int kind);
static void jan_activate(const char *path);
static void open_sel(void) {
  Node *n = &nodes[sel_level * NSL + sel_slot];
  msg_t = 1.6f;
  if (xa0 && xa_kind == 1) {
    if (n->status != ST_EMPTY) { char pth[64]; snprintf(pth, sizeof pth, "%s", n->path); xa0_toggle_kind(0); jan_activate(pth); }
    return;
  }
  if (n->cat == 12) { snprintf(msg, sizeof msg, "AVISO: NADA E OFICIAL"); return; }
  if (n->status == ST_LOCK) { snprintf(msg, sizeof msg, "ACESSO NEGADO: %s", n->id); return; }
  if (n->status == ST_RES) { snprintf(msg, sizeof msg, "RESERVADO: %s", n->id); return; }
  if (n->status == ST_EMPTY) { snprintf(msg, sizeof msg, "VAZIO"); return; }
  if (demo) { snprintf(msg, sizeof msg, "DEMO: %s", n->id); return; }
  if (n->isdir) {
    char *sb = sub[sel_level];
    size_t L = strlen(sb);
    if (L + strlen(n->full) + 2 < sizeof sub[0]) { snprintf(sb + L, sizeof sub[0] - L, "%s%s", L ? "/" : "", n->full); }
    char nm[64]; snprintf(nm, sizeof nm, "%s", n->full);
    pageof[sel_level] = 0; sel_slot = 0;
    rescan_level(sel_level); rescan_rel();
    snprintf(msg, sizeof msg, "ENTRANDO: %.40s", nm);
    return;
  }
  if (is_cmdfile(n)) {
    char c[400];
    if (!cmd_read(n->path, c, sizeof c)) { snprintf(msg, sizeof msg, "ARQUIVO .CMD SEM COMANDO"); return; }
    snprintf(msg, sizeof msg, "EXECUTANDO %.24s", n->name);
    printf("CMD %s\n", c); fflush(stdout);
    run_cmd(c);
    return;
  }
  snprintf(msg, sizeof msg, "ABRINDO %s", n->id);
  printf("OPEN %s %s\n", n->id, n->path);
  fflush(stdout);
  spawn_open(n);
}
static void go_back(void) {
  char *sb = sub[sel_level], *sl = strrchr(sb, '/');
  if (!sb[0]) { snprintf(msg, sizeof msg, "JA ESTA NA RAIZ"); msg_t = 1.2f; return; }
  if (sl) *sl = 0; else sb[0] = 0;
  pageof[sel_level] = 0;
  rescan_level(sel_level); rescan_rel();
}
static void page_move(int d) {
  int pages = (levtotal[sel_level] + NSL - 1) / NSL, np = pageof[sel_level] + d;
  if (np < 0 || np >= pages) return;
  pageof[sel_level] = np; rescan_level(sel_level); rescan_rel();
}

static int app_window_up(Display *d, Window root, Window self) {
  Window r, p, *ch = 0;
  unsigned n = 0;
  int found = 0, sw = DisplayWidth(d, DefaultScreen(d)), sh = DisplayHeight(d, DefaultScreen(d));
  if (!XQueryTree(d, root, &r, &p, &ch, &n)) return 0;
  for (unsigned i = 0; i < n && !found; i++) {
    XWindowAttributes a;
    if (ch[i] == self || !XGetWindowAttributes(d, ch[i], &a)) continue;

    if (a.map_state != IsViewable || a.class == InputOnly) continue;
    if (a.width < 64 || a.height < 48) continue;
    if (a.width >= sw * 9 / 10 && a.height <= 64) continue;
    if (a.x + a.width <= 0 || a.x >= sw || a.y + a.height <= 0 || a.y >= sh) continue;
    found = 1;
  }
  if (ch) XFree(ch);
  return found;
}

enum { TX_NONE, TX_BROWSER, TX_ATNAME, TX_ATCMD, TX_EZNAME, TX_NICK, TX_CMDNAME, TX_CMDLINE, TX_KEYWIN, TX_KEYMIN, TX_KEYPAN, TX_KEYFEC };
static char cmd_target[760];
static void ez_after_name(void);
static void ez_start(int force);
static int txmode;
static char txbuf[300], txprompt[48], txname[48];
static const char *envd(const char *name, const char *def);
static int parse_hotkey(const char *spec, unsigned *kc, unsigned *mods);
static void grab_hotkeys(void);
static void txt_begin(int mode, const char *prompt, const char *init) {
  txmode = mode;
  snprintf(txprompt, sizeof txprompt, "%s", prompt);
  snprintf(txbuf, sizeof txbuf, "%s", init);
}

static int cfg_file(const char *name, char *out, size_t n) {
  const char *x = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
  if (!strcmp(name, "config") && getenv("LAINNAV_CONFIG")) { snprintf(out, n, "%s", getenv("LAINNAV_CONFIG")); return 1; }
  if (x && *x) snprintf(out, n, "%s/lainnav/%s", x, name);
  else if (h) snprintf(out, n, "%s/.config/lainnav/%s", h, name);
  else return 0;
  return 1;
}
static int nk_file(char *o, size_t n) { return cfg_file("nos", o, n); }
static void cfg_mkdir(const char *file) {
  char d[600]; snprintf(d, sizeof d, "%s", file);
  for (char *p = d + 1; *p; p++) if (*p == '/') { *p = 0; mkdir(d, 0755); *p = '/'; }
}

static int config_set(const char *key, const char *val) {
  char path[600], *buf = 0; size_t len = 0;
  if (!cfg_file("config", path, sizeof path)) return 0;
  cfg_mkdir(path);
  FILE *f = fopen(path, "r");
  char out[16384]; out[0] = 0;
  if (f) {
    char line[1100];
    while (fgets(line, sizeof line, f)) {
      const char *p = line; while (*p == ' ' || *p == '\t') p++;
      size_t kl = strlen(key);
      if (!strncmp(p, key, kl) && (p[kl] == ' ' || p[kl] == '=' || p[kl] == '\t')) continue;
      if (strlen(out) + strlen(line) < sizeof out - 2) strcat(out, line);
    }
    fclose(f);
  }
  (void) buf; (void) len;
  f = fopen(path, "w");
  if (!f) return 0;
  fputs(out, f);
  if (out[0] && out[strlen(out) - 1] != '\n') fputc('\n', f);
  fprintf(f, "%s = %s\n", key, val);
  fclose(f);
  return 1;
}

#define MAXAT 64
static char at_name[MAXAT][48], at_cmd[MAXAT][256];
static int at_n, atopen, atsel, atdel;
static void at_load(void) {
  char path[600]; at_n = 0;
  if (!cfg_file("atalhos", path, sizeof path)) return;
  FILE *f = fopen(path, "r");
  if (!f) return;
  char line[600];
  while (at_n < MAXAT && fgets(line, sizeof line, f)) {
    char *bar = strchr(line, '|');
    if (line[0] == '#' || !bar) continue;
    *bar = 0;
    char *n = line, *c = bar + 1;
    while (*n == ' ') n++;
    for (char *e = n + strlen(n); e > n && e[-1] == ' '; ) *--e = 0;
    while (*c == ' ') c++;
    size_t L = strlen(c); while (L && (c[L - 1] == '\n' || c[L - 1] == '\r' || c[L - 1] == ' ')) c[--L] = 0;
    if (!*n || !*c) continue;
    snprintf(at_name[at_n], sizeof at_name[0], "%s", n);
    snprintf(at_cmd[at_n], sizeof at_cmd[0], "%s", c);
    at_n++;
  }
  fclose(f);
}
static void at_save(void) {
  char path[600];
  if (!cfg_file("atalhos", path, sizeof path)) return;
  cfg_mkdir(path);
  FILE *f = fopen(path, "w");
  if (!f) return;
  fputs("# nome | comando   (criado pelo LainNav, F2)\n", f);
  for (int i = 0; i < at_n; i++) fprintf(f, "%s | %s\n", at_name[i], at_cmd[i]);
  fclose(f);
}

static int sysopen, syssel, sysconfirm, desktop_mode, sysmode;
static const char *sysitem[] = { "TERMINAL", "WIRED (NAVEGADOR)", "DEFINIR NAVEGADOR", "DEFINIR TECLAS", "RELER PASTAS", "REINICIAR", "DESLIGAR", "SAIR DA SESSAO" };
#define NSYS 8
static const char *termitem[] = { "TERMINAL (USUARIO)", "TERMINAL (ROOT)", "TERMINAL (CONVIDADO)", "VOLTAR" };
#define NTERM 4
#define SYSN (sysmode ? NTERM : NSYS)
#define SYSLABEL(i) (sysmode ? termitem[i] : sysitem[i])
#define SYS_QUIT 7

static int is_chromium_token(const char *tok) {
  static const char *prog[] = { "brave", "chromium", "chrome", "google-chrome", "vivaldi", "opera", "microsoft-edge", "msedge", "electron", "hydra", "hydralauncher", "discord", "vesktop", "signal-desktop", "slack", "obsidian", "vscodium", "element-desktop", 0 };
  static const char *fid[] = { "com.brave.", "org.chromium.", "com.google.chrome", "com.vivaldi.", "com.opera.", "com.microsoft.edge", "io.github.ungoogled_software.", 0 };
  char low[200]; size_t n = 0;
  for (const char *c = tok; *c && n < sizeof low - 1; c++) low[n++] = (char) tolower((unsigned char) *c);
  low[n] = 0;
  const char *base = strrchr(low, '/'); base = base ? base + 1 : low;
  for (int i = 0; prog[i]; i++) {
    size_t L = strlen(prog[i]);
    if (!strncmp(base, prog[i], L) && (!base[L] || base[L] == '-' || base[L] == '_' || base[L] == '.')) return 1;
  }
  for (int i = 0; fid[i]; i++) if (!strncmp(low, fid[i], strlen(fid[i]))) return 1;
  return 0;
}
static const char *sandbox_fix(const char *cmd, char *out, size_t outn) {
  const char *extra = getenv("LAINNAV_CHROMIUM_FLAGS");
  int want_sb = geteuid() == 0 && !getenv("LAINNAV_NO_AUTOSANDBOX") && !strstr(cmd, "--no-sandbox");
  if (!want_sb && !(extra && *extra)) return cmd;
  if (strpbrk(cmd, ";|&<>`") || strstr(cmd, "$(")) return cmd;
  int sq = 0, dq = 0; for (const char *c = cmd; *c; c++) { if (*c == '\'') sq++; else if (*c == '"') dq++; }
  if ((sq & 1) || (dq & 1) || strlen(cmd) + (extra ? strlen(extra) : 0) + 32 >= outn) return cmd;
  char tmp[700]; snprintf(tmp, sizeof tmp, "%s", cmd);
  int hit = 0; char *sv = 0;
  for (char *t = strtok_r(tmp, " \t", &sv); t && !hit; t = strtok_r(0, " \t", &sv)) if (t[0] != '-' && !strchr(t, '=') && is_chromium_token(t)) hit = 1;
  if (!hit) return cmd;
  snprintf(out, outn, "%s%s%s%s%s", cmd, want_sb ? " --no-sandbox" : "", extra && *extra ? " " : "", extra && *extra ? extra : "", "");
  return out;
}

static int x_err(Display *d, XErrorEvent *e) { (void) d; (void) e; return 0; }
static void run_cmd(const char *cmd0) {
  char fixed[760]; const char *cmd = sandbox_fix(cmd0, fixed, sizeof fixed);
  if (getenv("LAINNAV_DRY")) { printf("CMD %s\n", cmd); fflush(stdout); return; }
  int lfd = log_open("atalho", cmd);
  pid_t pid = fork();
  if (pid != 0) { if (lfd >= 0) close(lfd); if (pid > 0) watch_add(pid, "COMANDO"); return; }
  child_io(lfd);
  execl("/bin/sh", "sh", "-c", cmd, (char *) NULL);
  _exit(127);
}
static const char *envd(const char *name, const char *def) { const char *e = getenv(name); return e && *e ? e : def; }

static void term_exec(int i) {
  const char *base = envd("LAINNAV_TERM", "xterm -fn fixed -fg '#d7d8e6' -bg '#05050c'");
  char cmd[900];
  if (i == 0) { run_cmd(base); return; }
  if (i == 1) {
    const char *o = getenv("LAINNAV_ROOTTERM");
    if (o && *o) { run_cmd(o); return; }
    if (geteuid() == 0) snprintf(cmd, sizeof cmd, "xterm -title 'ROOT' -fn fixed -fg '#ffd8d8' -bg '#2a0a10'");
    else snprintf(cmd, sizeof cmd, "xterm -title 'ROOT' -fn fixed -fg '#ffd8d8' -bg '#2a0a10' -e sh -c '"
      "if command -v doas >/dev/null 2>&1; then doas -s; elif command -v sudo >/dev/null 2>&1; then sudo -i; else su -; fi"
      " || { echo; echo \"nao foi possivel virar root (ENTER fecha)\"; read x; }'");
    run_cmd(cmd); return;
  }
  if (i == 2) {
    const char *g = envd("LAINNAV_GUEST", "convidado");
    for (const char *c = g; *c; c++) if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_' || *c == '-')) { snprintf(msg, sizeof msg, "NOME DE USUARIO INVALIDO"); msg_t = 2.0f; return; }
    snprintf(cmd, sizeof cmd, "xterm -title 'CONVIDADO' -fn fixed -fg '#d8e8d8' -bg '#08140c' -e sh -c '"
      "if ! id %s >/dev/null 2>&1; then echo \"o usuario %s nao existe. Como root: useradd -m %s && passwd %s\"; echo; echo \"ENTER fecha\"; read x; exit 1; fi; "
      "su - %s || { echo; echo \"falhou (ENTER fecha)\"; read x; }'", g, g, g, g, g);
    run_cmd(cmd);
  }
}
static void sys_exec(int i) {
  switch (i) {
  case 0: sysmode = 1; syssel = 0; sysopen = 1; return;
  case 1: run_cmd(envd("LAINNAV_WIRED", "wired || xdg-open https://lainarchive.com/")); break;
  case 2: ez_start(1); break;
  case 3: txt_begin(TX_KEYWIN, "TECLA DA LISTA DE JANELAS (EX: F3):", envd("LAINNAV_KEY_JANELAS", "F3")); break;
  case 4: rescan_all(); snprintf(msg, sizeof msg, "RELIDO"); msg_t = 1.0f; break;
  case 5: run_cmd(envd("LAINNAV_REBOOT", "loginctl reboot 2>/dev/null || doas -n reboot 2>/dev/null || sudo -n reboot 2>/dev/null || reboot")); break;
  case 6: run_cmd(envd("LAINNAV_POWEROFF", "loginctl poweroff 2>/dev/null || doas -n poweroff 2>/dev/null || sudo -n poweroff 2>/dev/null || poweroff")); break;
  case 7: run_cmd(envd("LAINNAV_QUIT", "pkill -x lainwm")); break;
  }
}
static void sys_key(KeySym k) {
  if (k == XK_Escape || k == XK_F1) { if (sysmode && k == XK_Escape) { sysmode = 0; syssel = 0; } else { sysopen = 0; sysmode = 0; } sysconfirm = 0; }
  else if (k == XK_Up) { syssel = (syssel + SYSN - 1) % SYSN; sysconfirm = 0; }
  else if (k == XK_Down) { syssel = (syssel + 1) % SYSN; sysconfirm = 0; }
  else if (k == XK_Return || k == XK_space) {
    if (sysmode) {
      if (syssel == NTERM - 1) { sysmode = 0; syssel = 0; return; }
      term_exec(syssel); sysopen = 0; sysmode = 0; return;
    }
    if (syssel >= 5 && !sysconfirm) { sysconfirm = 1; return; }
    sys_exec(syssel); if (!sysmode) sysopen = 0; sysconfirm = 0;
  }
}
static void sys_draw(void) {
  int x0 = 70, y0 = 52, w = 180, h = 18 + SYSN * 13 + 14;
  box(x0 - 1, y0 - 1, x0 + w + 1, y0 + h + 1, 190);
  box(x0, y0, x0 + w, y0 + h, 12);
  htext(x0 + 8, y0 + 5, sysmode ? "TERMINAL" : "SISTEMA", 235);
  box(x0 + 4, y0 + 15, x0 + w - 4, y0 + 16, 90);
  for (int i = 0; i < SYSN; i++) {
    int y = y0 + 21 + i * 13;
    if (i == syssel) box(x0 + 4, y - 2, x0 + w - 4, y + 9, 225);
    htext(x0 + 10, y, SYSLABEL(i), i == syssel ? 14 : 190);
  }
  htext(x0 + 8, y0 + h - 11, sysconfirm ? "ENTER DE NOVO P/ CONFIRMAR" : "ENTER EXECUTA  ESC FECHA", sysconfirm ? 240 : 110);
}

static void at_draw(void) {
  int rows = at_n + 1, vis = rows > 8 ? 8 : rows, first = atsel >= vis ? atsel - vis + 1 : 0;
  int x0 = 50, y0 = 44, w = 220, h = 18 + vis * 13 + 14;
  box(x0 - 1, y0 - 1, x0 + w + 1, y0 + h + 1, 190);
  box(x0, y0, x0 + w, y0 + h, 12);
  htext(x0 + 8, y0 + 5, "ATALHOS", 235);
  box(x0 + 4, y0 + 15, x0 + w - 4, y0 + 16, 90);
  for (int r = 0; r < vis; r++) {
    int i = first + r, y = y0 + 21 + r * 13;
    if (i == atsel) box(x0 + 4, y - 2, x0 + w - 4, y + 9, 225);
    char b[60];
    if (i < at_n) snprintf(b, sizeof b, "%.34s", at_name[i]); else snprintf(b, sizeof b, "+ NOVO ATALHO");
    htext(x0 + 10, y, b, i == atsel ? 14 : 190);
  }
  const char *hint = atdel ? "X DE NOVO P/ APAGAR" : "ENTER EXECUTA  X APAGA  ESC";
  htext(x0 + 8, y0 + h - 11, hint, atdel ? 240 : 110);
}
static void ez_txt_icon(int x0, int y0);
static void txt_draw(void) {
  if (txmode == TX_EZNAME) { ez_txt_icon(40, 70); return; }
  int x0 = 40, y0 = 80, w = 240, h = 46;
  box(x0 - 1, y0 - 1, x0 + w + 1, y0 + h + 1, 190);
  box(x0, y0, x0 + w, y0 + h, 12);
  htext(x0 + 8, y0 + 5, txprompt, 235);
  box(x0 + 6, y0 + 18, x0 + w - 6, y0 + 32, 40);
  int L = (int) strlen(txbuf), maxc = (w - 20) / 6, off = L > maxc - 1 ? L - (maxc - 1) : 0;
  char b[64]; snprintf(b, sizeof b, "%s%s", txbuf + off, ((int) (tsec * 2) & 1) ? "_" : " ");
  htext(x0 + 10, y0 + 21, b, 235);
  htext(x0 + 8, y0 + h - 10, "ENTER SALVA ESC CANCELA CTRL+V COLA", 110);
}
static int txt_max(void) { return txmode == TX_ATNAME ? 40 : txmode == TX_NICK ? 7 : txmode == TX_CMDNAME ? 40 : 250; }
static void txt_paste(void) {
  FILE *f = popen("{ xclip -o -selection clipboard || xsel -b -o || xclip -o -selection primary || xsel -p -o; } 2>/dev/null", "r");
  if (!f) { snprintf(msg, sizeof msg, "SEM XCLIP/XSEL"); msg_t = 2.0f; return; }
  char buf[1024]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0;
  if (pclose(f) != 0 && !n) { snprintf(msg, sizeof msg, "COLAR: INSTALE XCLIP"); msg_t = 2.5f; return; }
  size_t L = strlen(txbuf); int mx = txt_max();
  for (size_t i = 0; i < n && L < (size_t) mx; i++) {
    unsigned char c = (unsigned char) buf[i];
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    if (c < 32 || c > 126) continue;
    if (c == ' ' && L == 0) continue;
    txbuf[L++] = (char) c;
  }
  while (L && txbuf[L - 1] == ' ') L--;
  txbuf[L] = 0;
}
static void txt_key(KeySym k, const char *ch) {
  if (k == XK_Escape) { txmode = TX_NONE; return; }
  if (k == XK_BackSpace) { size_t L = strlen(txbuf); if (L) txbuf[L - 1] = 0; return; }
  if (k == XK_Return || k == XK_KP_Enter) {
    if (txmode == TX_KEYWIN || txmode == TX_KEYMIN || txmode == TX_KEYPAN || txmode == TX_KEYFEC) {
      unsigned kc, md;
      if (!parse_hotkey(txbuf, &kc, &md)) { snprintf(msg, sizeof msg, "TECLA INVALIDA: %.20s", txbuf); msg_t = 2.0f; return; }
      int w1 = txmode == TX_KEYWIN, w3 = txmode == TX_KEYPAN, w4 = txmode == TX_KEYFEC;
      setenv(w1 ? "LAINNAV_KEY_JANELAS" : w3 ? "LAINNAV_KEY_PANICO" : w4 ? "LAINNAV_KEY_FECHAR" : "LAINNAV_KEY_MINIMIZAR", txbuf, 1);
      config_set(w1 ? "key_janelas" : w3 ? "key_panico" : w4 ? "key_fechar" : "key_minimizar", txbuf);
      grab_hotkeys();
      if (w1) txt_begin(TX_KEYMIN, "TECLA P/ MINIMIZAR (EX: ALT+M):", envd("LAINNAV_KEY_MINIMIZAR", "Alt+M"));
      else if (!w3 && !w4) txt_begin(TX_KEYPAN, "TECLA DO PANICO, 2X (EX: F4):", envd("LAINNAV_KEY_PANICO", "F4"));
      else if (w3) txt_begin(TX_KEYFEC, "TECLA P/ FECHAR A JANELA (EX: F5):", envd("LAINNAV_KEY_FECHAR", "F5"));
      else { snprintf(msg, sizeof msg, "TECLAS SALVAS"); msg_t = 1.6f; txmode = TX_NONE; }
      return;
    }
    if (txmode == TX_CMDNAME) {
      char nm[64]; int j = 0;
      for (const char *c = txbuf; *c && j < 40; c++) nm[j++] = (*c == ' ' || *c == '/' || *c == '|' || *c == '\\') ? '-' : *c;
      nm[j] = 0;
      if (!j || nm[0] == '.') { snprintf(msg, sizeof msg, "NOME INVALIDO"); msg_t = 1.6f; txmode = TX_NONE; return; }
      size_t L = strlen(cmd_target); snprintf(cmd_target + L, sizeof cmd_target - L, "/%s.cmd", nm);
      txt_begin(TX_CMDLINE, "COMANDO DE TERMINAL:", ""); return;
    }
    if (txmode == TX_CMDLINE) {
      FILE *f = fopen(cmd_target, "w");
      if (f) { fprintf(f, "# comando de terminal deste no (LainNav). 1a linha sem # e executada.\n%s\n", txbuf); fclose(f);
        rescan_level(sel_level); rescan_rel(); snprintf(msg, sizeof msg, "COMANDO SALVO"); }
      else snprintf(msg, sizeof msg, "ERRO AO GRAVAR");
      msg_t = 1.6f; txmode = TX_NONE; return;
    }
    if (txmode == TX_NICK) {
      Node *n = &nodes[sel_level * NSL + sel_slot];
      if (n->path[0]) { nk_set(n->path, txbuf); rescan_level(sel_level); rescan_rel();
        snprintf(msg, sizeof msg, txbuf[0] ? "NO RENOMEADO" : "NOME ORIGINAL"); msg_t = 1.6f; }
      txmode = TX_NONE; return;
    }
    if (!txbuf[0] && txmode != TX_EZNAME) { txmode = TX_NONE; return; }
    if (txmode == TX_EZNAME) { ez_after_name(); return; }
    if (txmode == TX_BROWSER) {
      setenv("LAINNAV_WIRED", txbuf, 1);
      snprintf(msg, sizeof msg, config_set("wired", txbuf) ? "NAVEGADOR SALVO" : "ERRO AO SALVAR"); msg_t = 1.6f;
      txmode = TX_NONE;
    } else if (txmode == TX_ATNAME) {
      for (char *p = txbuf; *p; p++) if (*p == '|') *p = '/';
      snprintf(txname, sizeof txname, "%s", txbuf);
      txt_begin(TX_ATCMD, "COMANDO OU CAMINHO:", "");
    } else if (txmode == TX_ATCMD) {
      if (at_n < MAXAT) {
        snprintf(at_name[at_n], sizeof at_name[0], "%s", txname);
        snprintf(at_cmd[at_n], sizeof at_cmd[0], "%s", txbuf);
        atsel = at_n; at_n++; at_save();
        snprintf(msg, sizeof msg, "ATALHO CRIADO: %.30s", txname); msg_t = 1.6f;
      }
      txmode = TX_NONE;
    }
    return;
  }
  size_t L = strlen(txbuf);
  if (ch[0] >= 32 && ch[0] < 127 && L < (txmode == TX_ATNAME ? 40 : txmode == TX_NICK ? 7 : txmode == TX_CMDNAME ? 40 : 250)) { txbuf[L] = ch[0]; txbuf[L + 1] = 0; }
}
static void at_key(KeySym k) {
  int rows = at_n + 1;
  if (k == XK_Escape || k == XK_F2) { atopen = 0; atdel = 0; }
  else if (k == XK_Up) { atsel = (atsel + rows - 1) % rows; atdel = 0; }
  else if (k == XK_Down) { atsel = (atsel + 1) % rows; atdel = 0; }
  else if ((k == XK_x || k == XK_Delete) && atsel < at_n) {
    if (!atdel) { atdel = 1; return; }
    for (int i = atsel; i < at_n - 1; i++) { memcpy(at_name[i], at_name[i + 1], sizeof at_name[0]); memcpy(at_cmd[i], at_cmd[i + 1], sizeof at_cmd[0]); }
    at_n--; atdel = 0; if (atsel >= at_n) atsel = at_n; at_save();
  }
  else if (k == XK_Return || k == XK_space) {
    atdel = 0;
    if (atsel >= at_n) { if (at_n >= MAXAT) return; atopen = 0; ez_start(-1); }
    else { run_cmd(at_cmd[atsel]); snprintf(msg, sizeof msg, "ABRINDO: %.30s", at_name[atsel]); msg_t = 1.6f; atopen = 0; }
  }
}

#define ICS 24
typedef struct { char name[64]; char cmd[300]; char icon[200]; unsigned char tile[ICS * ICS]; int loaded, has; } App;
static App *apps; static int napps, capapps, ezscanned;
enum { EZ_NONE, EZ_MODE, EZ_LIST, EZ_BROWSE, EZ_DEST };
static int ezmode, ezsel, ezforce = -1, ezdest;
static App ezpick;
static char ez_name[64];

static void apps_add(const char *file) {
  FILE *f = fopen(file, "r");
  if (!f) return;
  char line[700], name[64] = "", exec[300] = "", icon[200] = "";
  int in = 0, skip = 0, term = 0, isapp = 1, seen = 0;
  while (fgets(line, sizeof line, f)) {
    size_t L = strlen(line);
    while (L && (line[L - 1] == '\n' || line[L - 1] == '\r')) line[--L] = 0;
    if (line[0] == '[') { in = !strcmp(line, "[Desktop Entry]"); if (in) seen = 1; else if (seen) break; continue; }
    if (!in) continue;
    if (!strncmp(line, "Name=", 5) && !name[0]) snprintf(name, sizeof name, "%s", line + 5);
    else if (!strncmp(line, "Exec=", 5) && !exec[0]) snprintf(exec, sizeof exec, "%s", line + 5);
    else if (!strncmp(line, "Icon=", 5)) snprintf(icon, sizeof icon, "%s", line + 5);
    else if (!strcmp(line, "NoDisplay=true") || !strcmp(line, "Hidden=true")) skip = 1;
    else if (!strcmp(line, "Terminal=true")) term = 1;
    else if (!strncmp(line, "Type=", 5) && strcmp(line + 5, "Application")) isapp = 0;
  }
  fclose(f);
  if (skip || !isapp || !name[0] || !exec[0] || napps >= 800) return;
  char cmd[300]; size_t j = 0;
  for (size_t i = 0; exec[i] && j < sizeof cmd - 1; i++) {
    if (exec[i] == '%' && exec[i + 1]) { if (exec[i + 1] == '%') cmd[j++] = '%'; i++; continue; }
    cmd[j++] = exec[i];
  }
  cmd[j] = 0;
  {
    char tmp[300]; size_t k = 0;
    for (char *tok = cmd; *tok;) {
      while (*tok == ' ') tok++;
      char *end = tok; while (*end && *end != ' ') end++;
      size_t tl = (size_t) (end - tok);
      int marker = tl && tok[0] == '@' && tok[1] == '@' && (tl == 2 || (tl == 3 && (tok[2] == 'u' || tok[2] == 'f')));
      if (tl && !marker && k + tl + 2 < sizeof tmp) { if (k) tmp[k++] = ' '; memcpy(tmp + k, tok, tl); k += tl; }
      tok = end;
    }
    tmp[k] = 0;
    if (k) snprintf(cmd, sizeof cmd, "%s", tmp);
  }
  j = strlen(cmd);
  while (j && cmd[j - 1] == ' ') cmd[--j] = 0;
  for (int i = 0; i < napps; i++) if (!strcmp(apps[i].name, name)) return;
  if (napps == capapps) { capapps = capapps ? capapps * 2 : 128; apps = realloc(apps, (size_t) capapps * sizeof *apps); }
  App *a = &apps[napps++];
  memset(a, 0, sizeof *a);
  snprintf(a->name, sizeof a->name, "%s", name);
  if (term) snprintf(a->cmd, sizeof a->cmd, "xterm -e %s", cmd); else snprintf(a->cmd, sizeof a->cmd, "%s", cmd);
  snprintf(a->icon, sizeof a->icon, "%s", icon);
}
static int cmpapp(const void *a, const void *b) { return strcasecmp(((const App *) a)->name, ((const App *) b)->name); }
#define APP_DIRS_MAX 24
static char appdir[APP_DIRS_MAX][520];
static int nappdir;
static void add_appdir(const char *fmt, const char *arg) {
  char p[520];
  if (nappdir >= APP_DIRS_MAX) return;
  if (arg) snprintf(p, sizeof p, fmt, arg); else snprintf(p, sizeof p, "%s", fmt);
  for (int q = 0; q < nappdir; q++) if (!strcmp(appdir[q], p)) return;
  snprintf(appdir[nappdir++], sizeof appdir[0], "%s", p);
}
static void apps_scan(void) {
  const char *h = getenv("HOME"), *xh = getenv("XDG_DATA_HOME"), *xd = getenv("XDG_DATA_DIRS");
  nappdir = 0;
  if (xh && *xh) add_appdir("%s/applications", xh); else if (h) add_appdir("%s/.local/share/applications", h);
  if (h) add_appdir("%s/.local/share/flatpak/exports/share/applications", h);
  if (xd && *xd) {
    char tmp[1024], *sv = 0; snprintf(tmp, sizeof tmp, "%s", xd);
    for (char *t = strtok_r(tmp, ":", &sv); t; t = strtok_r(0, ":", &sv)) if (*t) add_appdir("%s/applications", t);
  }
  add_appdir("/usr/share/applications", 0);
  add_appdir("/usr/local/share/applications", 0);
  add_appdir("/var/lib/flatpak/exports/share/applications", 0);
  add_appdir("/var/lib/snapd/desktop/applications", 0);
  if (h) add_appdir("%s/.nix-profile/share/applications", h);
  add_appdir("/run/current-system/sw/share/applications", 0);
  napps = 0;
  for (int i = 0; i < nappdir; i++) {
    DIR *dp = opendir(appdir[i]);
    if (!dp) continue;
    struct dirent *de;
    while ((de = readdir(dp))) {
      size_t L = strlen(de->d_name);
      if (L < 9 || strcmp(de->d_name + L - 8, ".desktop")) continue;
      char p[1100]; snprintf(p, sizeof p, "%s/%s", appdir[i], de->d_name);
      apps_add(p);
    }
    closedir(dp);
  }
  if (napps) qsort(apps, (size_t) napps, sizeof apps[0], cmpapp);
  ezscanned = 1;
}
static int find_icon(const char *icon, char *out, size_t n) {
  if (!icon[0]) return 0;
  if (icon[0] == '/') { snprintf(out, n, "%s", icon); return access(out, R_OK) == 0; }
  const char *h = getenv("HOME");
  char base[6][400]; int nb = 0;
  snprintf(base[nb++], 400, "/usr/share/icons");
  snprintf(base[nb++], 400, "/usr/local/share/icons");
  snprintf(base[nb++], 400, "/var/lib/flatpak/exports/share/icons");
  if (h) { snprintf(base[nb++], 400, "%s/.local/share/icons", h); snprintf(base[nb++], 400, "%s/.local/share/flatpak/exports/share/icons", h); }
  static const char *sz[] = { "48x48", "64x64", "128x128", "256x256", "32x32", "96x96", "72x72", "24x24", "512x512", 0 };
  static const char *themes[] = { "hicolor", "Adwaita", "gnome", "Humanity", "breeze", "Papirus", 0 };
  for (int t = 0; themes[t]; t++) for (int b = 0; b < nb; b++) for (int s = 0; sz[s]; s++) {
    snprintf(out, n, "%s/%s/%s/apps/%s.png", base[b], themes[t], sz[s], icon);
    if (access(out, R_OK) == 0) return 1;
  }
  snprintf(out, n, "/usr/share/pixmaps/%s.png", icon);
  return access(out, R_OK) == 0;
}
static void app_tile(App *a) {
  if (a->loaded) return;
  a->loaded = 1;
  char p[600];
  if (!find_icon(a->icon, p, sizeof p)) return;
  unsigned char *g = png_load_gray(p, ICS, ICS);
  if (g) { memcpy(a->tile, g, sizeof a->tile); free(g); a->has = 1; }
}

static void ic_draw(int x, int y, const App *a, int sc) {
  static const int B[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
  int sz = ICS * sc;
  if (!a || !a->has) {
    box(x, y, x + sz - 1, y, 130); box(x, y + sz - 1, x + sz - 1, y + sz - 1, 130);
    box(x, y, x, y + sz - 1, 130); box(x + sz - 1, y, x + sz - 1, y + sz - 1, 130);
    htext(x + sz / 2 - 3, y + sz / 2 - 5, "?", 160);
    return;
  }
  for (int py = 0; py < sz; py++) for (int px = 0; px < sz; px++) {
    int X = x + px, Y = y + py;
    if (X < 0 || X >= W || Y < 0 || Y >= H) continue;
    float v = a->tile[(py / sc) * ICS + px / sc] * 5.0f / 255.0f + B[py & 3][px & 3] / 16.0f - 0.45f;
    int q = v < 0 ? 0 : v > 5 ? 5 : (int) v, g = q * 51;
    unsigned char *o = &rgb[(Y * W + X) * 3];
    o[0] = o[1] = o[2] = (unsigned char) g;
  }
}

static char bpath[500], bn[512][160]; static char bdir[512]; static int bnn;
static void browse_load(void) {
  bnn = 0;
  if (strcmp(bpath, "/")) { snprintf(bn[0], sizeof bn[0], ".."); bdir[0] = 1; bnn = 1; }
  DIR *dp = opendir(bpath);
  if (!dp) return;
  struct dirent *de;
  int start = bnn;
  while ((de = readdir(dp)) && bnn < 512) {
    if (de->d_name[0] == '.') continue;
    char p[700]; snprintf(p, sizeof p, "%s/%s", bpath, de->d_name);
    struct stat st;
    if (stat(p, &st) != 0) continue;
    snprintf(bn[bnn], sizeof bn[0], "%s", de->d_name); bdir[bnn] = S_ISDIR(st.st_mode) ? 1 : 0; bnn++;
  }
  closedir(dp);
  for (int i = start; i < bnn; i++) for (int j = i + 1; j < bnn; j++)
    if (bdir[j] > bdir[i] || (bdir[j] == bdir[i] && strcasecmp(bn[j], bn[i]) < 0)) {
      char t[160]; memcpy(t, bn[i], sizeof t); memcpy(bn[i], bn[j], sizeof t); memcpy(bn[j], t, sizeof t);
      char td = bdir[i]; bdir[i] = bdir[j]; bdir[j] = td;
    }
}
static void ez_pick_file(const char *path, const char *fname) {
  memset(&ezpick, 0, sizeof ezpick);
  char q[420]; size_t j = 0;
  q[j++] = '\'';
  for (const char *c = path; *c && j < sizeof q - 6; c++) { if (*c == '\'') { memcpy(q + j, "'\\''", 4); j += 4; } else q[j++] = *c; }
  q[j++] = '\''; q[j] = 0;
  snprintf(ezpick.cmd, sizeof ezpick.cmd, "%s", q);
  snprintf(ezpick.name, sizeof ezpick.name, "%s", fname);
  char *dot = strrchr(ezpick.name, '.'); if (dot && dot != ezpick.name) *dot = 0;
  ezpick.loaded = 1;
}
static void ez_save(int dest);
static void ez_to_name(void) {
  if (ezforce == 1) { snprintf(ez_name, sizeof ez_name, "%.60s", ezpick.name); ez_save(1); return; }
  ezmode = EZ_NONE; txt_begin(TX_EZNAME, "NOME DO ATALHO:", ezpick.name);
}
static void ez_save(int dest) {
  if (dest == 0) {
    if (at_n >= MAXAT) snprintf(msg, sizeof msg, "LISTA CHEIA (%d ATALHOS)", MAXAT);
    if (at_n < MAXAT) {
      snprintf(at_name[at_n], sizeof at_name[0], "%s", ez_name);
      snprintf(at_cmd[at_n], sizeof at_cmd[0], "%s", ezpick.cmd);
      atsel = at_n; at_n++; at_save();
      snprintf(msg, sizeof msg, "ATALHO CRIADO: %.30s", ez_name);
    }
  } else {
    setenv("LAINNAV_WIRED", ezpick.cmd, 1);
    snprintf(msg, sizeof msg, config_set("wired", ezpick.cmd) ? "NAVEGADOR: %.30s" : "ERRO AO SALVAR (%.20s)", ez_name);
  }
  msg_t = 1.8f; ezmode = EZ_NONE;
}
static void ez_after_name(void) {
  for (char *p = txbuf; *p; p++) if (*p == '|') *p = '/';
  snprintf(ez_name, sizeof ez_name, "%s", txbuf[0] ? txbuf : ezpick.name);
  txmode = TX_NONE;
  if (ezforce == 1) ez_save(1); else { ezmode = EZ_DEST; ezdest = 0; }
}
static void ez_start(int force) { ezmode = EZ_MODE; ezsel = 0; ezforce = force; }

#define EZL_X 30
#define EZL_Y 22
#define EZL_W 260
#define EZ_VIS 5
static void ez_draw(void) {
  if (ezmode == EZ_MODE) {
    int x0 = 60, y0 = 70, w = 200, h = 18 + 2 * 13 + 14;
    box(x0 - 1, y0 - 1, x0 + w + 1, y0 + h + 1, 190); box(x0, y0, x0 + w, y0 + h, 12);
    htext(x0 + 8, y0 + 5, ezforce == 1 ? "DEFINIR NAVEGADOR" : "NOVO ATALHO", 235);
    box(x0 + 4, y0 + 15, x0 + w - 4, y0 + 16, 90);
    static const char *it[2] = { "FACIL (ESCOLHER APLICATIVO)", "MANUAL (DIGITAR O COMANDO)" };
    for (int i = 0; i < 2; i++) { int y = y0 + 21 + i * 13; if (i == ezsel) box(x0 + 4, y - 2, x0 + w - 4, y + 9, 225); htext(x0 + 10, y, it[i], i == ezsel ? 14 : 190); }
    htext(x0 + 8, y0 + h - 11, "ENTER ESCOLHE  ESC FECHA", 110);
  } else if (ezmode == EZ_LIST) {
    int rows = napps + 1, first = ezsel >= EZ_VIS ? ezsel - EZ_VIS + 1 : 0;
    int h = 20 + EZ_VIS * 28 + 16;
    box(EZL_X - 1, EZL_Y - 1, EZL_X + EZL_W + 1, EZL_Y + h + 1, 190); box(EZL_X, EZL_Y, EZL_X + EZL_W, EZL_Y + h, 12);
    char t[48]; snprintf(t, sizeof t, "APLICATIVOS  %d", napps);
    htext(EZL_X + 8, EZL_Y + 5, t, 235);
    box(EZL_X + 4, EZL_Y + 15, EZL_X + EZL_W - 4, EZL_Y + 16, 90);
    for (int r = 0; r < EZ_VIS && first + r < rows; r++) {
      int i = first + r, y = EZL_Y + 20 + r * 28;
      if (i == ezsel) box(EZL_X + 4, y, EZL_X + EZL_W - 4, y + 26, 225);
      if (i == 0) { ic_draw(EZL_X + 8, y + 1, 0, 1); htext(EZL_X + 40, y + 9, "ESCOLHER ARQUIVO...", i == ezsel ? 14 : 190); continue; }
      App *a = &apps[i - 1];
      app_tile(a);
      ic_draw(EZL_X + 8, y + 1, a, 1);
      char b[48]; snprintf(b, sizeof b, "%.34s", a->name);
      htext(EZL_X + 40, y + 9, b, i == ezsel ? 14 : 190);
    }
    char f[60]; if (ezsel > 0) snprintf(f, sizeof f, "%.42s", apps[ezsel - 1].cmd); else snprintf(f, sizeof f, "LETRA PULA  ENTER ESCOLHE  ESC VOLTA");
    htext(EZL_X + 8, EZL_Y + h - 11, f, 110);
  } else if (ezmode == EZ_BROWSE) {
    int vis = 9, first = ezsel >= vis ? ezsel - vis + 1 : 0, h = 20 + vis * 13 + 14;
    box(EZL_X - 1, EZL_Y - 1, EZL_X + EZL_W + 1, EZL_Y + h + 1, 190); box(EZL_X, EZL_Y, EZL_X + EZL_W, EZL_Y + h, 12);
    int L = (int) strlen(bpath); char t[60]; snprintf(t, sizeof t, "%s", bpath + (L > 40 ? L - 40 : 0));
    htext(EZL_X + 8, EZL_Y + 5, t, 235);
    box(EZL_X + 4, EZL_Y + 15, EZL_X + EZL_W - 4, EZL_Y + 16, 90);
    for (int r = 0; r < vis && first + r < bnn; r++) {
      int i = first + r, y = EZL_Y + 20 + r * 13;
      if (i == ezsel) box(EZL_X + 4, y - 2, EZL_X + EZL_W - 4, y + 9, 225);
      char b[60]; snprintf(b, sizeof b, "%s%.38s", bdir[i] ? "/" : " ", bn[i]);
      htext(EZL_X + 10, y, b, i == ezsel ? 14 : (bdir[i] ? 235 : 170));
    }
    htext(EZL_X + 8, EZL_Y + h - 11, "ENTER ABRE/ESCOLHE  BS SOBE  ESC", 110);
  } else if (ezmode == EZ_DEST) {
    int x0 = 40, y0 = 50, w = 240, h = 110;
    box(x0 - 1, y0 - 1, x0 + w + 1, y0 + h + 1, 190); box(x0, y0, x0 + w, y0 + h, 12);
    htext(x0 + 8, y0 + 5, "CONFIRMAR ATALHO", 235);
    box(x0 + 4, y0 + 15, x0 + w - 4, y0 + 16, 90);
    ic_draw(x0 + 10, y0 + 22, &ezpick, 2);
    char b[60]; snprintf(b, sizeof b, "%.28s", ez_name); htext(x0 + 70, y0 + 28, b, 235);
    snprintf(b, sizeof b, "%.28s", ezpick.cmd); htext(x0 + 70, y0 + 42, b, 130);
    static const char *it[2] = { "F2  ATALHOS GERAIS", "F1  NAVEGADOR (TROCA O ATUAL)" };
    for (int i = 0; i < 2; i++) { int y = y0 + 76 + i * 13; if (i == ezdest) box(x0 + 4, y - 2, x0 + w - 4, y + 9, 225); htext(x0 + 10, y, it[i], i == ezdest ? 14 : 190); }
    htext(x0 + 8, y0 + h - 11, "ENTER SALVA  ESC CANCELA", 110);
  }
}
static void ez_key(KeySym k) {
  if (ezmode == EZ_MODE) {
    if (k == XK_Escape) ezmode = EZ_NONE;
    else if (k == XK_Up || k == XK_Down) ezsel ^= 1;
    else if (k == XK_Return || k == XK_space) {
      if (ezsel == 0) { if (!ezscanned) apps_scan(); ezmode = EZ_LIST; ezsel = napps ? 1 : 0; }
      else { ezmode = EZ_NONE; if (ezforce == 1) txt_begin(TX_BROWSER, "COMANDO DO NAVEGADOR:", getenv("LAINNAV_WIRED") ? getenv("LAINNAV_WIRED") : ""); else txt_begin(TX_ATNAME, "NOME DO ATALHO:", ""); }
    }
  } else if (ezmode == EZ_LIST) {
    int rows = napps + 1;
    if (k == XK_Escape) { ezmode = EZ_MODE; ezsel = 0; }
    else if (k == XK_Up) ezsel = (ezsel + rows - 1) % rows;
    else if (k == XK_Down) ezsel = (ezsel + 1) % rows;
    else if (k == XK_Prior) ezsel = ezsel > 5 ? ezsel - 5 : 0;
    else if (k == XK_Next) ezsel = ezsel + 5 < rows ? ezsel + 5 : rows - 1;
    else if (k >= XK_a && k <= XK_z) {
      for (int n = 1; n <= napps; n++) { int i = 1 + (ezsel - 1 + n + napps) % napps; if (napps && tolower((unsigned char) apps[i - 1].name[0]) == (int) k) { ezsel = i; break; } }
    }
    else if (k == XK_Return || k == XK_space) {
      if (ezsel == 0) { const char *h = getenv("HOME"); snprintf(bpath, sizeof bpath, "%s", h ? h : "/"); ezmode = EZ_BROWSE; ezsel = 0; browse_load(); }
      else { ezpick = apps[ezsel - 1]; app_tile(&apps[ezsel - 1]); ezpick = apps[ezsel - 1]; ez_to_name(); }
    }
  } else if (ezmode == EZ_BROWSE) {
    if (k == XK_Escape) { ezmode = EZ_LIST; ezsel = 0; }
    else if (k == XK_Up && bnn) ezsel = (ezsel + bnn - 1) % bnn;
    else if (k == XK_Down && bnn) ezsel = (ezsel + 1) % bnn;
    else if (k == XK_BackSpace || ((k == XK_Return || k == XK_space) && bnn && !strcmp(bn[ezsel], ".."))) {
      char *sl = strrchr(bpath, '/'); if (sl && sl != bpath) *sl = 0; else snprintf(bpath, sizeof bpath, "/");
      ezsel = 0; browse_load();
    } else if ((k == XK_Return || k == XK_space) && bnn) {
      char p[700]; snprintf(p, sizeof p, "%s%s%s", bpath, strcmp(bpath, "/") ? "/" : "", bn[ezsel]);
      if (bdir[ezsel]) { snprintf(bpath, sizeof bpath, "%s", p); ezsel = 0; browse_load(); }
      else { ez_pick_file(p, bn[ezsel]); ez_to_name(); }
    }
  } else if (ezmode == EZ_DEST) {
    if (k == XK_Escape) ezmode = EZ_NONE;
    else if (k == XK_Up || k == XK_Down) ezdest ^= 1;
    else if (k == XK_Return || k == XK_space) ez_save(ezdest);
  }
}

static void ez_txt_icon(int x0, int y0) {
  int w = 240, h = 74;
  box(x0 - 1, y0 - 1, x0 + w + 1, y0 + h + 1, 190); box(x0, y0, x0 + w, y0 + h, 12);
  ic_draw(x0 + 10, y0 + 8, &ezpick, 2);
  htext(x0 + 70, y0 + 8, txprompt, 235);
  char c[40]; snprintf(c, sizeof c, "%.32s", ezpick.cmd); htext(x0 + 70, y0 + 20, c, 120);
  box(x0 + 66, y0 + 34, x0 + w - 6, y0 + 48, 40);
  int L = (int) strlen(txbuf), maxc = (w - 80) / 6, off = L > maxc - 1 ? L - (maxc - 1) : 0;
  char b[64]; snprintf(b, sizeof b, "%s%s", txbuf + off, ((int) (tsec * 2) & 1) ? "_" : " ");
  htext(x0 + 70, y0 + 37, b, 235);
  htext(x0 + 8, y0 + h - 11, "ENTER CONTINUA  ESC CANCELA", 110);
}
static int hit_at(int lx, int ly, int *vo) {
  for (int h = nhits - 1; h >= 0; h--)
    if (lx >= hits[h].x0 && lx <= hits[h].x1 && ly >= hits[h].y0 && ly <= hits[h].y1) { *vo = hits[h].vo; return hits[h].i; }
  return -1;
}
static void key(KeySym k);
static void open_sel(void);

static void click_at(int lx, int ly, int dbl) {
  if (sysopen) {
    int x0 = 70, y0 = 52, w = 180, h = 18 + SYSN * 13 + 14;
    if (lx < x0 || lx > x0 + w || ly < y0 || ly > y0 + h) { sysopen = 0; sysmode = 0; sysconfirm = 0; return; }
    int row = (ly - (y0 + 19)) / 13;
    if (row >= 0 && row < SYSN) {
      if (row != syssel) { syssel = row; sysconfirm = 0; return; }
      key(XK_Return);
    }
    return;
  }
  if (ezmode) {
    if (ezmode == EZ_MODE) {
      int x0 = 60, y0 = 70, w = 200, h = 58;
      if (lx < x0 || lx > x0 + w || ly < y0 || ly > y0 + h) { ezmode = EZ_NONE; return; }
      int row = (ly - (y0 + 19)) / 13;
      if (row >= 0 && row < 2) { if (row != ezsel) ezsel = row; else ez_key(XK_Return); }
    } else if (ezmode == EZ_LIST) {
      int h = 20 + EZ_VIS * 28 + 16, rows = napps + 1, first = ezsel >= EZ_VIS ? ezsel - EZ_VIS + 1 : 0;
      if (lx < EZL_X || lx > EZL_X + EZL_W || ly < EZL_Y || ly > EZL_Y + h) { ezmode = EZ_NONE; return; }
      int row = (ly - (EZL_Y + 20)) / 28;
      if (row >= 0 && row < EZ_VIS && first + row < rows) { if (first + row != ezsel) ezsel = first + row; else ez_key(XK_Return); }
    } else if (ezmode == EZ_BROWSE) {
      int vis = 9, h = 20 + vis * 13 + 14, first = ezsel >= vis ? ezsel - vis + 1 : 0;
      if (lx < EZL_X || lx > EZL_X + EZL_W || ly < EZL_Y || ly > EZL_Y + h) { ezmode = EZ_NONE; return; }
      int row = (ly - (EZL_Y + 18)) / 13;
      if (row >= 0 && row < vis && first + row < bnn) { if (first + row != ezsel) ezsel = first + row; else ez_key(XK_Return); }
    } else if (ezmode == EZ_DEST) {
      int x0 = 40, y0 = 50, w = 240, h = 110;
      if (lx < x0 || lx > x0 + w || ly < y0 || ly > y0 + h) { ezmode = EZ_NONE; return; }
      int row = (ly - (y0 + 74)) / 13;
      if (row >= 0 && row < 2) { if (row != ezdest) ezdest = row; else ez_key(XK_Return); }
    }
    return;
  }
  if (atopen) {
    int rows = at_n + 1, vis = rows > 8 ? 8 : rows, first = atsel >= vis ? atsel - vis + 1 : 0;
    int x0 = 50, y0 = 44, w = 220, h = 18 + vis * 13 + 14;
    if (lx < x0 || lx > x0 + w || ly < y0 || ly > y0 + h) { atopen = 0; return; }
    int row = (ly - (y0 + 19)) / 13;
    if (row >= 0 && row < vis) {
      if (first + row != atsel) { atsel = first + row; atdel = 0; return; }
      at_key(XK_Return);
    }
    return;
  }
  for (int l = 0; l < NLV && !xa0; l++) {
    int y = 184 - l * 11;
    if (lx >= 4 && lx <= 16 && ly >= y - 1 && ly <= y + 9) { sel_level = l; cam_t = l * LVH; return; }
  }
  int vo, i = hit_at(lx, ly, &vo);
  if (i < 0) return;
  int same = i == sel_level * NSL + sel_slot && nodes[i].level + vo * NLV == (int) floorf(cam_t / LVH + .5f);
  sel_level = nodes[i].level; sel_slot = nodes[i].slot;
  cam_t = (nodes[i].level + vo * NLV) * LVH;
  if (dbl && same) open_sel();
}

static void xa0_toggle_kind(int kind) {
  if (!xa0) {
    xa_kind = kind;
    if (kind == 0) { char dir[700]; if (xa_dir(dir, sizeof dir)) mkdir(dir, 0700); }
    else { win_list_load(); if (!nwl) { snprintf(msg, sizeof msg, "NENHUMA JANELA ABERTA"); msg_t = 1.6f; return; } }
    xa_back_lv = sel_level; xa_back_sl = sel_slot;
    xa0 = 1; sub[XA_LV][0] = 0; pageof[XA_LV] = 0;
    sel_level = XA_LV; sel_slot = 0; camy = cam_t = XA_LV * LVH;
    sysopen = atopen = 0;
    rescan_level(XA_LV); rescan_rel();
    if (kind == 1 && gdpy) { XRaiseWindow(gdpy, gself); XSetInputFocus(gdpy, gself, RevertToPointerRoot, CurrentTime); XFlush(gdpy); }
  } else {
    int was = xa_kind;
    xa0 = 0; xa_kind = 0; sub[XA_LV][0] = 0; pageof[XA_LV] = 0;
    rescan_level(XA_LV); rescan_rel();
    sel_level = xa_back_lv; sel_slot = xa_back_sl; camy = cam_t = sel_level * LVH;
    if (was == 1 && gdpy) { XLowerWindow(gdpy, gself); XFlush(gdpy); }
  }
  rot = -node_ang(sel_level * NSL + sel_slot);
}
static void xa0_toggle(void) { xa0_toggle_kind(0); }

static void jan_activate(const char *path) {
  unsigned long id = 0; if (sscanf(path, "win:%lu", &id) != 1 || !gdpy) return;
  XEvent ev; memset(&ev, 0, sizeof ev);
  ev.xclient.type = ClientMessage; ev.xclient.window = (Window) id; ev.xclient.message_type = XInternAtom(gdpy, "_NET_ACTIVE_WINDOW", False);
  ev.xclient.format = 32; ev.xclient.data.l[0] = 2; ev.xclient.data.l[1] = CurrentTime;
  XSendEvent(gdpy, grootw, False, SubstructureRedirectMask | SubstructureNotifyMask, &ev);
  XFlush(gdpy);
}

static Window active_client(void) {
  if (!gdpy) return 0;
  Window f = 0; Atom t; int fm; unsigned long n, rest; unsigned char *data = 0;
  if (XGetWindowProperty(gdpy, grootw, XInternAtom(gdpy, "_NET_ACTIVE_WINDOW", False), 0, 1, False, XA_WINDOW, &t, &fm, &n, &rest, &data) == Success && data) { if (n) f = *(Window *) data; XFree(data); }
  if (!f) { int rv; XGetInputFocus(gdpy, &f, &rv); }
  if (!f || f == gself || f == grootw || f == PointerRoot) return 0;
  win_list_load();
  for (int up = 0; up < 5 && f; up++) {
    for (int i = 0; i < nwl; i++) if (wl[i].w == f) return f;
    Window r, par, *ch = 0; unsigned nc;
    if (!XQueryTree(gdpy, f, &r, &par, &ch, &nc)) break;
    if (ch) XFree(ch);
    if (par == r || !par) break;
    f = par;
  }
  return 0;
}
static void minimize_active(void) {
  Window f = active_client();
  if (!f) { snprintf(msg, sizeof msg, "NADA PARA MINIMIZAR"); msg_t = 1.4f; return; }
  XIconifyWindow(gdpy, f, DefaultScreen(gdpy)); XFlush(gdpy);
}

static void close_active(void) {
  Window f = active_client();
  if (!f) { snprintf(msg, sizeof msg, "NADA PARA FECHAR"); msg_t = 1.4f; return; }
  Atom prot = XInternAtom(gdpy, "WM_PROTOCOLS", False), del = XInternAtom(gdpy, "WM_DELETE_WINDOW", False);
  Atom *pl = 0; int np = 0, polite = 0;
  if (XGetWMProtocols(gdpy, f, &pl, &np)) { for (int i = 0; i < np; i++) if (pl[i] == del) polite = 1; XFree(pl); }
  if (polite) {
    XEvent ev; memset(&ev, 0, sizeof ev);
    ev.xclient.type = ClientMessage; ev.xclient.window = f; ev.xclient.message_type = prot; ev.xclient.format = 32;
    ev.xclient.data.l[0] = (long) del; ev.xclient.data.l[1] = CurrentTime;
    XSendEvent(gdpy, f, False, NoEventMask, &ev);
  } else XKillClient(gdpy, f);
  XFlush(gdpy);
}

static float panic_t = -100.0f; static int panic_armed;
static int pk_protected_name(const char *c) {
  static const char *keep[] = { "lainwm", "lainnav", "lainwm-session", "Xorg", "X", "Xwayland", "xinit", "startx", "dbus-daemon", "dbus-launch",
    "dbus-run-sessio", "pipewire", "pipewire-pulse", "wireplumber", "pulseaudio", "elogind", "elogind-daemon", "runsv", "runsvdir", "sshd",
    "ssh-agent", "gpg-agent", "agetty", "login", "systemd", "xrdb", 0 };
  for (int i = 0; keep[i]; i++) if (!strcmp(c, keep[i])) return 1;
  return 0;
}
static int pk_ppid(int pid) {
  char f[64], b[512]; snprintf(f, sizeof f, "/proc/%d/stat", pid);
  FILE *fp = fopen(f, "r"); if (!fp) return 0;
  size_t n = fread(b, 1, sizeof b - 1, fp); fclose(fp); b[n] = 0;
  char *r = strrchr(b, ')'); if (!r) return 0;
  int pp = 0; char st; if (sscanf(r + 1, " %c %d", &st, &pp) != 2) return 0;
  return pp;
}
#define EBUF (512 * 1024)
static int pk_collect(int *out, int max, const char *disp) {
  static char *ebuf; if (!ebuf && !(ebuf = malloc(EBUF))) return 0;
  int anc[64], na = 0;
  for (int p = (int) getpid(); p > 1 && na < 64; p = pk_ppid(p)) anc[na++] = p;
  DIR *d = opendir("/proc"); if (!d) return 0;
  struct dirent *de; int n = 0; char want[160]; snprintf(want, sizeof want, "DISPLAY=%s", disp);
  size_t wl = strlen(want);
  while ((de = readdir(d)) && n < max) {
    int pid = atoi(de->d_name); if (pid <= 1) continue;
    int prot = 0; for (int i = 0; i < na; i++) if (anc[i] == pid) prot = 1;
    if (prot) continue;
    char f[64], comm[64] = ""; snprintf(f, sizeof f, "/proc/%d/comm", pid);
    FILE *fp = fopen(f, "r"); if (!fp) continue;
    if (fgets(comm, sizeof comm, fp)) comm[strcspn(comm, "\n")] = 0;
    fclose(fp);
    if (pk_protected_name(comm)) continue;
    snprintf(f, sizeof f, "/proc/%d/status", pid); fp = fopen(f, "r"); if (!fp) continue;
    char ln[256]; int uid = -1;
    while (fgets(ln, sizeof ln, fp)) if (!strncmp(ln, "Uid:", 4)) { sscanf(ln + 4, "%d", &uid); break; }
    fclose(fp);
    if (uid != (int) getuid()) continue;
    snprintf(f, sizeof f, "/proc/%d/environ", pid); fp = fopen(f, "r"); if (!fp) continue;
    size_t en = fread(ebuf, 1, EBUF - 1, fp); fclose(fp); ebuf[en] = 0; char *eb = ebuf;
    int hit = 0;
    for (size_t i = 0; i < en; ) { size_t L = strlen(eb + i); if (L >= wl && !strncmp(eb + i, want, wl) && L == wl) { hit = 1; break; } i += L + 1; }
    if (hit) out[n++] = pid;
  }
  closedir(d);
  return n;
}
static int panic_kill(void) {
  const char *disp = getenv("DISPLAY"); if (!disp || !*disp) return 0;
  int pids[1024]; int n = pk_collect(pids, 1024, disp);
  for (int i = 0; i < n; i++) kill(pids[i], SIGTERM);
  struct timespec ts = { 1, 500000000 }; nanosleep(&ts, 0);
  int killed = 0;
  int again[1024]; int m = pk_collect(again, 1024, disp);
  for (int i = 0; i < m; i++) { kill(again[i], SIGKILL); killed++; }
  return n;
}
static void panic_press(void) {
  float now = tsec;
  if (panic_armed && now - panic_t < 3.0f) {
    panic_armed = 0;
    int n = panic_kill();
    snprintf(msg, sizeof msg, "ENCERRADOS %d PROCESSOS", n); msg_t = 4.0f;
    if (gdpy) { XLowerWindow(gdpy, gself); XFlush(gdpy); }
    return;
  }
  panic_armed = 1; panic_t = now;
  snprintf(msg, sizeof msg, "PANICO: APERTE DE NOVO P/ FECHAR TUDO"); msg_t = 3.0f;
  if (gdpy) { XRaiseWindow(gdpy, gself); XFlush(gdpy); }
}
static void panic_tick(void) {
  if (panic_armed && tsec - panic_t >= 3.0f) { panic_armed = 0; if (gdpy && !(xa0 && xa_kind)) { XLowerWindow(gdpy, gself); XFlush(gdpy); } }
}

static int parse_hotkey(const char *spec, unsigned *kc, unsigned *mods) {
  char b[80]; snprintf(b, sizeof b, "%s", spec); *mods = 0;
  char *last = b;
  for (char *p = b, *q; (q = strchr(p, '+')); p = q + 1) {
    *q = 0;
    if (!strcasecmp(p, "alt")) *mods |= Mod1Mask; else if (!strcasecmp(p, "ctrl") || !strcasecmp(p, "control")) *mods |= ControlMask;
    else if (!strcasecmp(p, "shift")) *mods |= ShiftMask; else if (!strcasecmp(p, "super") || !strcasecmp(p, "win")) *mods |= Mod4Mask; else return 0;
    last = q + 1;
  }
  if (!*last) return 0;
  char name[40]; snprintf(name, sizeof name, "%s", last);
  if (name[1] == 0 && name[0] >= 'A' && name[0] <= 'Z') name[0] = (char) (name[0] + 32);
  else if (name[0] == 'f') name[0] = 'F';
  KeySym ks = XStringToKeysym(name);
  if (ks == NoSymbol || !gdpy) return 0;
  KeyCode c = XKeysymToKeycode(gdpy, ks);
  if (!c) return 0;
  *kc = c; return 1;
}
#define NHK 4
static unsigned hk_kc[NHK], hk_mod[NHK];
static void grab_hotkeys(void) {
  if (!gdpy) return;
  XUngrabKey(gdpy, AnyKey, AnyModifier, grootw);
  const char *spec[NHK] = { getenv("LAINNAV_KEY_JANELAS") && *getenv("LAINNAV_KEY_JANELAS") ? getenv("LAINNAV_KEY_JANELAS") : "F3",
                          getenv("LAINNAV_KEY_MINIMIZAR") && *getenv("LAINNAV_KEY_MINIMIZAR") ? getenv("LAINNAV_KEY_MINIMIZAR") : "Alt+M",
                          getenv("LAINNAV_KEY_PANICO") && *getenv("LAINNAV_KEY_PANICO") ? getenv("LAINNAV_KEY_PANICO") : "F4",
                          getenv("LAINNAV_KEY_FECHAR") && *getenv("LAINNAV_KEY_FECHAR") ? getenv("LAINNAV_KEY_FECHAR") : "F5" };
  static const char *dflt[NHK] = { "F3", "Alt+M", "F4", "F5" };
  for (int i = 0; i < NHK; i++) {
    if (!parse_hotkey(spec[i], &hk_kc[i], &hk_mod[i]) && !parse_hotkey(dflt[i], &hk_kc[i], &hk_mod[i])) { hk_kc[i] = 0; continue; }
    static const unsigned extra[4] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
    for (int e = 0; e < 4; e++) XGrabKey(gdpy, (int) hk_kc[i], hk_mod[i] | extra[e], grootw, True, GrabModeAsync, GrabModeAsync);
  }
  XFlush(gdpy);
}

static int hotkey_event(unsigned kc, unsigned state) {
  unsigned st = state & (ShiftMask | ControlMask | Mod1Mask | Mod4Mask);
  if (hk_kc[0] && kc == hk_kc[0] && st == hk_mod[0]) { xa0_toggle_kind(1); return 1; }
  if (hk_kc[1] && kc == hk_kc[1] && st == hk_mod[1]) { minimize_active(); return 1; }
  if (hk_kc[2] && kc == hk_kc[2] && st == hk_mod[2]) { panic_press(); return 1; }
  if (hk_kc[3] && kc == hk_kc[3] && st == hk_mod[3]) { close_active(); return 1; }
  return 0;
}
static void key(KeySym k) {
  if (xa0) {
    if (k == XK_Escape) { xa0_toggle(); return; }
    if (xa_kind && (k == XK_BackSpace || k == XK_n || k == XK_r || k == XK_Prior || k == XK_Next)) return;
    if (k == XK_Up || k == XK_Down || k == XK_F1 || k == XK_F2 || k == XK_c) { snprintf(msg, sizeof msg, "XA0: SO ARQUIVOS (ALT+A SAI)"); msg_t = 1.4f; return; }
  }
  if (txmode) return;
  if (ezmode) { ez_key(k); return; }
  if (atopen) { at_key(k); return; }
  if (sysopen) { sys_key(k); return; }
  if (k == XK_F1) { sysopen = 1; sysmode = 0; syssel = 0; sysconfirm = 0; atopen = 0; return; }
  if (k == XK_F2) { atopen = 1; atsel = 0; atdel = 0; sysopen = 0; return; }
  if (k == XK_Left)  { sel_slot = (sel_slot + NSL - 1) % NSL; }
  else if (k == XK_Right) { sel_slot = (sel_slot + 1) % NSL; }
  else if (k == XK_Up) { sel_level = (sel_level + 1) % NLV; cam_t += LVH; }
  else if (k == XK_Down) { sel_level = (sel_level + NLV - 1) % NLV; cam_t -= LVH; }
  else if (k == XK_Prior) page_move(-1);
  else if (k == XK_Next) page_move(1);
  else if (k == XK_BackSpace) go_back();
  else if (k == XK_c) {
    Node *n = &nodes[sel_level * NSL + sel_slot];
    if (demo || n->cat == 12 || n->cat == 9 || n->cat == 1) { snprintf(msg, sizeof msg, "ESTA CATEGORIA NAO GUARDA COMANDOS"); msg_t = 1.6f; }
    else if (n->status == ST_EMPTY) {
      char dirs[2][700]; cat_dirs(n->cat, sel_level, dirs);
      mkdir(dirs[0], 0755);
      snprintf(cmd_target, sizeof cmd_target, "%s", dirs[0]);
      txt_begin(TX_CMDNAME, "NOME DO NO:", "");
    } else if (is_cmdfile(n)) {
      char c[400]; cmd_read(n->path, c, sizeof c);
      snprintf(cmd_target, sizeof cmd_target, "%s", n->path);
      txt_begin(TX_CMDLINE, "COMANDO DE TERMINAL:", c);
    } else { snprintf(msg, sizeof msg, "USE C NUM SLOT VAZIO OU NO .CMD"); msg_t = 1.8f; }
  }
  else if (k == XK_n) {
    Node *n = &nodes[sel_level * NSL + sel_slot];
    if (n->path[0]) { const char *c = nk_get(n->path); txt_begin(TX_NICK, "NOME DO NO (VAZIO=ORIGINAL):", c ? c : n->name); }
    else { snprintf(msg, sizeof msg, "ESTE NO NAO PODE SER RENOMEADO"); msg_t = 1.6f; }
  }
  else if (k == XK_r) { rescan_all(); snprintf(msg, sizeof msg, "RELIDO"); msg_t = 1.0f; }
  else if (k == XK_Tab) {
    Node *n = &nodes[sel_level * NSL + sel_slot];
    static int rr;
    if (n->nrel) { int t = n->rel[rr++ % n->nrel]; goto_node(nodes[t].level, nodes[t].slot); }
  } else if (k == XK_Return || k == XK_space) open_sel();
}

static void frame(void) { render_scene(); dither(); if (xa0 && !xa_kind) glitch(); hud(); if (sysopen) sys_draw(); if (atopen) at_draw(); if (ezmode) ez_draw(); if (txmode) txt_draw(); }

static int write_ppm(const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f) return 1;
  fprintf(f, "P6\n%d %d\n255\n", W * SC, H * SC);
  for (int y = 0; y < H * SC; y++)
    for (int x = 0; x < W * SC; x++) fwrite(&rgb[((y / SC) * W + x / SC) * 3], 1, 3, f);
  fclose(f);
  return 0;
}

int main(int argc, char **argv) {
  const char *shot = NULL;
  int want_xa0 = 0, lv = 0, sl = 0, mid = 0, init_only = 0, desktop = 0, welcome = 1;
  float t0 = 1.0f;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
    else if (!strcmp(argv[i], "--level") && i + 1 < argc) lv = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--sel") && i + 1 < argc) sl = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--t") && i + 1 < argc) t0 = (float) atof(argv[++i]);
    else if (!strcmp(argv[i], "--mid")) mid = 1;
    else if (!strcmp(argv[i], "--demo")) demo = 1;
    else if (!strcmp(argv[i], "--root") && i + 1 < argc) snprintf(root, sizeof root, "%s", argv[++i]);
    else if (!strcmp(argv[i], "--init")) init_only = 1;
    else if (!strcmp(argv[i], "--desktop")) desktop = 1;
    else if (!strcmp(argv[i], "--no-welcome")) welcome = 0;
    else if (!strcmp(argv[i], "--xa0")) want_xa0 = 1;
  }
  nk_load();
  init_data();
  at_load();
  if (init_only) return do_init();
  sel_level = lv < 0 ? 0 : lv >= NLV ? NLV - 1 : lv;
  sel_slot = ((sl % NSL) + NSL) % NSL;
  camy = cam_t = sel_level * LVH;
  tsec = t0;
  rot = -node_ang(sel_level * NSL + sel_slot);
  for (int i = 0; i < NN; i++) { phi[i] = i * 1.3f + node_spin(i) * t0; selk[i] = 0; }
  selk[sel_level * NSL + sel_slot] = 1; phi[sel_level * NSL + sel_slot] = 0;
  if (want_xa0) xa0_toggle();
  if (shot) {
    if (mid) { rot += DELTA * 0.5f; rotv = -2.2f; }
    step(0.0001f);
    frame();
    return write_ppm(shot);
  }

  Display *d = XOpenDisplay(0);
  if (!d) { fprintf(stderr, "lainnav: sem display\n"); return 1; }
  XSetErrorHandler(x_err);
  gdpy = d; grootw = RootWindow(d, DefaultScreen(d));
  signal(SIGPIPE, SIG_IGN); signal(SIGHUP, SIG_IGN);
  int s = DefaultScreen(d);
  Window rootw = RootWindow(d, s);
  int sw = DisplayWidth(d, s), sh = DisplayHeight(d, s);
  int ow = W * SC, oh = H * SC, ox = 0, oy = 0;
  Window w;
  if (desktop) {
#ifdef LAINNAV_WITH_BOOT
    XFontStruct *bf = XLoadQueryFont(d, "-*-fixed-medium-r-*-*-14-*-*-*-*-*-iso8859-1");
    if (!bf) bf = XLoadQueryFont(d, "fixed");
    if (welcome && bf && getenv("LAINNAV_INTRO") && atoi(getenv("LAINNAV_INTRO")) > 0) boot_sequence_run(d, s, rootw, bf);
    else boot_sequence_install_background(d, s, rootw);
#endif
    int sc = SC;
    if (getenv("LAINNAV_SCALE") && atoi(getenv("LAINNAV_SCALE")) > 0) sc = atoi(getenv("LAINNAV_SCALE"));
    while (sc > 1 && (W * sc > sw || H * sc > sh)) sc--;
    ow = W * sc; oh = H * sc;
    ox = (sw - ow) / 2; oy = (sh - oh) / 2;
    XSetWindowAttributes at; memset(&at, 0, sizeof at);
    at.override_redirect = True; at.background_pixel = BlackPixel(d, s);
    at.event_mask = ExposureMask | KeyPressMask | ButtonPressMask | EnterWindowMask | StructureNotifyMask | PointerMotionMask;
    w = XCreateWindow(d, rootw, 0, 0, (unsigned) sw, (unsigned) sh, 0, CopyFromParent, InputOutput,
                      CopyFromParent, CWOverrideRedirect | CWBackPixel | CWEventMask, &at);
    XStoreName(d, w, "LainNav");
    XMapRaised(d, w);
    XSetInputFocus(d, w, RevertToPointerRoot, CurrentTime);
    desktop_mode = 1;
  } else {
    w = XCreateSimpleWindow(d, rootw, 0, 0, W * SC, H * SC, 0, 0, 0);
    XStoreName(d, w, "LainNav");
    XSizeHints sz; memset(&sz, 0, sizeof sz);
    sz.flags = PMinSize | PMaxSize; sz.min_width = sz.max_width = W * SC; sz.min_height = sz.max_height = H * SC;
    XSetWMNormalHints(d, w, &sz);
    XSelectInput(d, w, KeyPressMask | ExposureMask | ButtonPressMask | PointerMotionMask);
    XMapWindow(d, w);
  }
  GC gc = XCreateGC(d, w, 0, 0);
  gself = w; grab_hotkeys();
  int depth = DefaultDepth(d, s);
  unsigned *px = malloc((size_t) ow * oh * 4);
  XImage *im = XCreateImage(d, DefaultVisual(d, s), (unsigned) depth, ZPixmap, 0, (char *) px, (unsigned) ow, (unsigned) oh, 32, 0);
  int *xm = malloc(sizeof(int) * (size_t) ow), *ym = malloc(sizeof(int) * (size_t) oh);
  for (int x = 0; x < ow; x++) { xm[x] = x * W / ow; }
  for (int y = 0; y < oh; y++) { ym[y] = y * H / oh; }
  struct timeval last; gettimeofday(&last, 0);
  int fd = ConnectionNumber(d), run = 1;
  Time lastc_t = 0;
  int paused = 0, dirty_in = 0;
  struct timeval probe = last;
  while (run) {
    while (XPending(d)) {
      XEvent e; XNextEvent(d, &e);
      if (e.type == KeyPress || e.type == ButtonPress || e.type == Expose) dirty_in = 1;
      if (e.type == KeyPress) {
        KeySym k = XLookupKeysym(&e.xkey, 0);
        if (!txmode && hotkey_event(e.xkey.keycode, e.xkey.state)) { dirty_in = 1; continue; }
        if (txmode) {
          if (((e.xkey.state & ControlMask) && (k == XK_v || k == XK_V)) || ((e.xkey.state & ShiftMask) && k == XK_Insert)) { txt_paste(); continue; }
          if ((e.xkey.state & ControlMask) && (k == XK_u || k == XK_U)) { txbuf[0] = 0; continue; }
          char cb[16] = { 0 }; KeySym ks; XLookupString(&e.xkey, cb, 15, &ks, 0);
          if (e.xkey.state & ControlMask) cb[0] = 0;
          txt_key(k, cb); continue;
        }
        if ((e.xkey.state & Mod1Mask) && (k == XK_l || k == XK_L || (xa0 && (k == XK_a || k == XK_A)))) xa0_toggle();
        else if (!desktop && !sysopen && !xa0 && (k == XK_Escape || k == XK_q)) run = 0;
        else if (desktop && k == XK_q && (e.xkey.state & ControlMask)) { sys_exec(SYS_QUIT); run = 0; }
        else key(k);
      } else if (e.type == ButtonPress) {
        if (desktop) XSetInputFocus(d, w, RevertToPointerRoot, CurrentTime);
        if (txmode) { if (e.xbutton.button == Button2) txt_paste(); continue; }
        if (e.xbutton.button == Button3 && ezmode) { ezmode = EZ_NONE; continue; }
        if (e.xbutton.button == Button3) { atopen = 0; sysopen = !sysopen; sysmode = 0; syssel = 0; sysconfirm = 0; }
        else if (e.xbutton.button == Button1) {
          int lx = (e.xbutton.x - ox) * W / ow, ly = (e.xbutton.y - oy) * H / oh;
          int dbl = lastc_t && e.xbutton.time >= lastc_t && e.xbutton.time - lastc_t <= 400;
          if (lx >= 0 && lx < W && ly >= 0 && ly < H) click_at(lx, ly, dbl);
          lastc_t = dbl ? 0 : e.xbutton.time;
        }
        else if (e.xbutton.button == Button4) key(XK_Up);
        else if (e.xbutton.button == Button5) key(XK_Down);
      } else if (e.type == MotionNotify) {
        int lx = (e.xmotion.x - ox) * W / ow, ly = (e.xmotion.y - oy) * H / oh, vo = 0;
        hov_i = (lx >= 0 && lx < W && ly >= 0 && ly < H && !sysopen) ? hit_at(lx, ly, &vo) : -1;
        hov_vo = vo;
      } else if (e.type == EnterNotify && desktop && e.xcrossing.mode == NotifyNormal && !app_window_up(d, rootw, w))
        XSetInputFocus(d, w, RevertToPointerRoot, CurrentTime);
    }
    watch_reap(); panic_tick();
    struct timeval now; gettimeofday(&now, 0);
    float dt = (now.tv_sec - last.tv_sec) + (now.tv_usec - last.tv_usec) / 1e6f;
    float period = 1.0f / FPS;

    if (desktop && (now.tv_sec - probe.tv_sec) + (now.tv_usec - probe.tv_usec) / 1e6f >= 0.4f) {
      probe = now;
      int up = app_window_up(d, rootw, w);
      if (xa0 && xa_kind) up = 0;
      if (up && !(xa0 && xa_kind)) XLowerWindow(d, w);
      if (up != paused) {
        paused = up; last = now; dt = 0;
        if (!up && desktop) XSetInputFocus(d, w, RevertToPointerRoot, CurrentTime);
      }
    }
    int redraw = 0;
    if (paused) { if (dirty_in) { redraw = 1; dt = 0; } }
    else if (dt >= period) { redraw = 1; if (dt > 0.1f) dt = 0.1f; }
    if (redraw) {
      last = now; dirty_in = 0;
      step(dt);
      frame();
      for (int y = 0; y < oh; y++) {
        const unsigned char *row = &rgb[ym[y] * W * 3];
        unsigned *o = &px[y * ow];
        for (int x = 0; x < ow; x++) {
          const unsigned char *p = &row[xm[x] * 3];
          o[x] = (unsigned) (p[0] << 16 | p[1] << 8 | p[2]);
        }
      }
      XPutImage(d, w, gc, im, 0, 0, ox, oy, (unsigned) ow, (unsigned) oh);
      XFlush(d);
      dt = 0;
    }
    fd_set fds; FD_ZERO(&fds); FD_SET(fd, &fds);
    float wait = paused ? 0.25f : period - dt;
    if (wait < 0.002f) wait = 0.002f;
    struct timeval tv = { 0, (long) (wait * 1e6f) };
    select(fd + 1, &fds, 0, 0, &tv);
  }
  return 0;
}
