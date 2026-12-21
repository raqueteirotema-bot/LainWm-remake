#ifndef PNGMINI_H
#define PNGMINI_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { const unsigned char *in; size_t inlen, incnt; unsigned char *out; size_t outlen, outcnt; long bitbuf; int bitcnt; int err; } PmState;
typedef struct { short count[16], symbol[288]; } PmHuff;

static int pm_bits(PmState *s, int need) {
  long val = s->bitbuf;
  while (s->bitcnt < need) {
    if (s->incnt >= s->inlen) { s->err = 1; return 0; }
    val |= (long) s->in[s->incnt++] << s->bitcnt;
    s->bitcnt += 8;
  }
  s->bitbuf = val >> need; s->bitcnt -= need;
  return (int) (val & ((1L << need) - 1));
}
static int pm_decode(PmState *s, const PmHuff *h) {
  int code = 0, first = 0, index = 0;
  for (int len = 1; len <= 15; len++) {
    code |= pm_bits(s, 1);
    if (s->err) return -1;
    int count = h->count[len];
    if (code - count < first) return h->symbol[index + (code - first)];
    index += count; first += count; first <<= 1; code <<= 1;
  }
  return -1;
}
static int pm_construct(PmHuff *h, const short *length, int n) {
  short offs[16];
  for (int l = 0; l <= 15; l++) h->count[l] = 0;
  for (int i = 0; i < n; i++) h->count[length[i]]++;
  if (h->count[0] == n) return 0;
  int left = 1;
  for (int l = 1; l <= 15; l++) { left <<= 1; left -= h->count[l]; if (left < 0) return left; }
  offs[1] = 0;
  for (int l = 1; l < 15; l++) offs[l + 1] = (short) (offs[l] + h->count[l]);
  for (int i = 0; i < n; i++) if (length[i]) h->symbol[offs[length[i]]++] = (short) i;
  return left;
}
static int pm_codes(PmState *s, const PmHuff *lc, const PmHuff *dc) {
  static const short lens[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
  static const short lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
  static const short dists[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
  static const short dext[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };
  int sym;
  do {
    sym = pm_decode(s, lc);
    if (sym < 0) return -1;
    if (sym < 256) {
      if (s->outcnt >= s->outlen) return -1;
      s->out[s->outcnt++] = (unsigned char) sym;
    } else if (sym > 256) {
      sym -= 257;
      if (sym >= 29) return -1;
      int len = lens[sym] + pm_bits(s, lext[sym]);
      int ds = pm_decode(s, dc);
      if (ds < 0 || ds >= 30) return -1;
      size_t dist = (size_t) dists[ds] + (size_t) pm_bits(s, dext[ds]);
      if (s->err || dist > s->outcnt || s->outcnt + (size_t) len > s->outlen) return -1;
      while (len--) { s->out[s->outcnt] = s->out[s->outcnt - dist]; s->outcnt++; }
    }
  } while (sym != 256);
  return 0;
}
static int pm_inflate(PmState *s) {
  int last;
  do {
    last = pm_bits(s, 1);
    int type = pm_bits(s, 2);
    if (s->err) return -1;
    if (type == 0) {
      s->bitbuf = 0; s->bitcnt = 0;
      if (s->incnt + 4 > s->inlen) return -1;
      unsigned len = s->in[s->incnt] | (unsigned) s->in[s->incnt + 1] << 8;
      s->incnt += 4;
      if (s->incnt + len > s->inlen || s->outcnt + len > s->outlen) return -1;
      memcpy(s->out + s->outcnt, s->in + s->incnt, len);
      s->incnt += len; s->outcnt += len;
    } else if (type == 1 || type == 2) {
      PmHuff lc, dc; short lengths[320];
      if (type == 1) {
        int i = 0;
        for (; i < 144; i++) lengths[i] = 8;
        for (; i < 256; i++) lengths[i] = 9;
        for (; i < 280; i++) lengths[i] = 7;
        for (; i < 288; i++) lengths[i] = 8;
        pm_construct(&lc, lengths, 288);
        for (i = 0; i < 30; i++) lengths[i] = 5;
        pm_construct(&dc, lengths, 30);
      } else {
        static const short order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
        int nlen = pm_bits(s, 5) + 257, ndist = pm_bits(s, 5) + 1, ncode = pm_bits(s, 4) + 4;
        if (nlen > 286 || ndist > 30) return -1;
        int i;
        for (i = 0; i < ncode; i++) lengths[order[i]] = (short) pm_bits(s, 3);
        for (; i < 19; i++) lengths[order[i]] = 0;
        if (pm_construct(&lc, lengths, 19) != 0) return -1;
        int idx = 0;
        while (idx < nlen + ndist) {
          int sym = pm_decode(s, &lc);
          if (sym < 0) return -1;
          if (sym < 16) lengths[idx++] = (short) sym;
          else {
            int len = 0, rep;
            if (sym == 16) { if (idx == 0) return -1; len = lengths[idx - 1]; rep = 3 + pm_bits(s, 2); }
            else if (sym == 17) rep = 3 + pm_bits(s, 3);
            else rep = 11 + pm_bits(s, 7);
            if (idx + rep > nlen + ndist) return -1;
            while (rep--) lengths[idx++] = (short) len;
          }
        }
        if (lengths[256] == 0) return -1;
        pm_construct(&lc, lengths, nlen);
        pm_construct(&dc, lengths + nlen, ndist);
      }
      if (pm_codes(s, &lc, &dc) < 0) return -1;
    } else return -1;
  } while (!last);
  return 0;
}

static unsigned pm_be32(const unsigned char *p) { return (unsigned) p[0] << 24 | (unsigned) p[1] << 16 | (unsigned) p[2] << 8 | p[3]; }
static int pm_paeth(int a, int b, int c) {
  int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
  return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

static unsigned char *png_load_gray(const char *path, int ow, int oh) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  fseek(f, 0, SEEK_END); long fl = ftell(f); fseek(f, 0, SEEK_SET);
  if (fl < 33 || fl > 8 * 1024 * 1024) { fclose(f); return 0; }
  unsigned char *file = malloc((size_t) fl);
  if (!file || fread(file, 1, (size_t) fl, f) != (size_t) fl) { fclose(f); free(file); return 0; }
  fclose(f);
  static const unsigned char sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
  unsigned char *idat = 0, *raw = 0, *res = 0;
  size_t idl = 0;
  unsigned w = 0, h = 0; int depth = 0, ctype = 0, interlace = 0;
  unsigned char plte[768]; int nplte = 0; unsigned char trns[256]; memset(trns, 255, sizeof trns);
  if (memcmp(file, sig, 8)) goto done;
  for (long p = 8; p + 12 <= fl;) {
    unsigned len = pm_be32(file + p);
    const unsigned char *ty = file + p + 4, *d = file + p + 8;
    if ((long) len > fl - p - 12) break;
    if (!memcmp(ty, "IHDR", 4) && len >= 13) { w = pm_be32(d); h = pm_be32(d + 4); depth = d[8]; ctype = d[9]; interlace = d[12]; }
    else if (!memcmp(ty, "PLTE", 4) && len <= 768) { memcpy(plte, d, len); nplte = (int) (len / 3); }
    else if (!memcmp(ty, "tRNS", 4) && ctype == 3 && len <= 256) memcpy(trns, d, len);
    else if (!memcmp(ty, "IDAT", 4)) {
      unsigned char *n = realloc(idat, idl + len);
      if (!n) goto done;
      idat = n; memcpy(idat + idl, d, len); idl += len;
    } else if (!memcmp(ty, "IEND", 4)) break;
    p += 12 + len;
  }
  if (!w || !h || w > 2048 || h > 2048 || interlace || !idat || idl < 3) goto done;
  int ch = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
  if (!ch || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)) goto done;
  if (ctype == 3 && !nplte) goto done;
  size_t bpp = (size_t) ((ch * depth + 7) / 8), stride = ((size_t) w * ch * depth + 7) / 8;
  size_t rawlen = (stride + 1) * h;
  raw = malloc(rawlen);
  if (!raw) goto done;
  PmState st; memset(&st, 0, sizeof st);
  st.in = idat + 2; st.inlen = idl - 2; st.out = raw; st.outlen = rawlen;
  if (pm_inflate(&st) < 0 || st.outcnt < rawlen) goto done;
  for (unsigned y = 0; y < h; y++) {
    unsigned char *row = raw + y * (stride + 1) + 1, *prev = y ? row - (stride + 1) : 0, ft = row[-1];
    for (size_t i = 0; i < stride; i++) {
      int a = i >= bpp ? row[i - bpp] : 0, b = prev ? prev[i] : 0, c = (prev && i >= bpp) ? prev[i - bpp] : 0, x = row[i];
      switch (ft) { case 1: x += a; break; case 2: x += b; break; case 3: x += (a + b) / 2; break; case 4: x += pm_paeth(a, b, c); break; default: break; }
      row[i] = (unsigned char) x;
    }
  }
  res = malloc((size_t) ow * oh);
  if (!res) goto done;
  for (int oy = 0; oy < oh; oy++) for (int ox = 0; ox < ow; ox++) {
    unsigned x0 = (unsigned) ((long) ox * w / ow), x1 = (unsigned) ((long) (ox + 1) * w / ow), y0 = (unsigned) ((long) oy * h / oh), y1 = (unsigned) ((long) (oy + 1) * h / oh);
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    double sl = 0, sa = 0; long n = 0;
    for (unsigned y = y0; y < y1 && y < h; y++) for (unsigned x = x0; x < x1 && x < w; x++) {
      const unsigned char *row = raw + y * (stride + 1) + 1;
      int r, g, b, a = 255;
      #define PM_SAMPLE(idx) (depth == 16 ? row[(size_t) (idx) * 2] : depth == 8 ? row[idx] : ((row[((size_t) (idx) * depth) / 8] >> (8 - depth - (int) (((size_t) (idx) * depth) % 8))) & ((1 << depth) - 1)))
      if (ctype == 3) { int v = PM_SAMPLE(x); r = plte[v * 3]; g = plte[v * 3 + 1]; b = plte[v * 3 + 2]; a = trns[v]; }
      else if (ctype == 0 || ctype == 4) { int v = PM_SAMPLE((size_t) x * ch); if (depth < 8) v = v * 255 / ((1 << depth) - 1); r = g = b = v; if (ctype == 4) a = PM_SAMPLE((size_t) x * ch + 1); }
      else { r = PM_SAMPLE((size_t) x * ch); g = PM_SAMPLE((size_t) x * ch + 1); b = PM_SAMPLE((size_t) x * ch + 2); if (ctype == 6) a = PM_SAMPLE((size_t) x * ch + 3); }
      #undef PM_SAMPLE
      sl += (0.30 * r + 0.59 * g + 0.11 * b) * a; sa += a; n++;
    }
    double tot = 255.0 * (double) n, bg = 18.0;
    res[oy * ow + ox] = (unsigned char) ((sl + bg * (tot - sa)) / tot);
  }
  { int mn = 255, mx = 0;
    for (int i = 0; i < ow * oh; i++) { if (res[i] < mn) mn = res[i]; if (res[i] > mx) mx = res[i]; }
    if (mx - mn > 24) for (int i = 0; i < ow * oh; i++) res[i] = (unsigned char) (14 + (res[i] - mn) * 230 / (mx - mn)); }
done:
  free(file); free(idat); free(raw);
  return res;
}
#endif
