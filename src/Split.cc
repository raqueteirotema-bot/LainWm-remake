#ifdef    HAVE_CONFIG_H
#  include "../config.h"
#endif

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/cursorfont.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <algorithm>

#include "Split.hh"
#include "lainwm.hh"
#include "Screen.hh"
#include "Toolbar.hh"
#include "Window.hh"
#include "Workspace.hh"

static const int GUT = 4;
static const float RSTEP = 0.05f;

Split::Split(BScreen *s) : scr(s), drag(0), grabbed(false) {
  dpy = scr->getBaseDisplay()->getXDisplay();
  tm = new BTimer(scr->getBaseDisplay(), this);
  tm->setTimeout(15);
  tm->fireOnce(True);
  curH = XCreateFontCursor(dpy, XC_sb_h_double_arrow);
  curV = XCreateFontCursor(dpy, XC_sb_v_double_arrow);

  static const unsigned lk[4] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
  KeyCode kc = XKeysymToKeycode(dpy, XK_End);
  if (kc) for (int i = 0; i < 4; i++)
    XGrabKey(dpy, kc, Mod4Mask | lk[i], scr->getRootWindow(), True, GrabModeAsync, GrabModeAsync);
}

Split::~Split() {
  for (size_t i = 0; i < wss.size(); i++) if (wss[i].root) { destroyGutters(wss[i].root); freeTree(wss[i].root); }
  if (tm) { if (tm->isTiming()) tm->stop(); delete tm; }
}

int Split::curWs() const { return scr->getCurrentWorkspace()->getWorkspaceID(); }
Split::WS &Split::W(int ws) { if (ws < 0) ws = 0; while ((int) wss.size() <= ws) wss.push_back(WS()); return wss[ws]; }
bool Split::isActive(int ws) const { return ws >= 0 && ws < (int) wss.size() && wss[ws].root != 0; }
bool Split::anyActive() const { for (size_t i = 0; i < wss.size(); i++) if (wss[i].root) return true; return false; }

bool Split::tileable(LainWMWindow *w) const {
  return w && !w->isTransient() && !w->isStuck() && !w->isFullscreen() && w->canTile();
}

void Split::schedule() { if (tm && !tm->isTiming()) tm->start(); }
void Split::timeout(void) { int ws = curWs(); if (isActive(ws)) apply(ws); }

void Split::freeTree(SplitNode *n) {
  if (!n) return;
  freeTree(n->a); freeTree(n->b);
  delete n;
}
void Split::destroyGutters(SplitNode *n) {
  if (!n) return;
  if (n->gutter != None) { XDestroyWindow(dpy, n->gutter); n->gutter = None; }
  destroyGutters(n->a); destroyGutters(n->b);
}
void Split::leaves(SplitNode *n, std::vector<SplitNode *> &out) {
  if (!n) return;
  if (!n->dir) { out.push_back(n); return; }
  leaves(n->a, out); leaves(n->b, out);
}
SplitNode *Split::leafOf(SplitNode *root, LainWMWindow *w) {
  std::vector<SplitNode *> v; leaves(root, v);
  for (size_t i = 0; i < v.size(); i++)
    if (std::find(v[i]->wins.begin(), v[i]->wins.end(), w) != v[i]->wins.end()) return v[i];
  return 0;
}
SplitNode *Split::findWin(LainWMWindow *w, int *ws) {
  for (size_t i = 0; i < wss.size(); i++) {
    SplitNode *l = leafOf(wss[i].root, w);
    if (l) { if (ws) *ws = (int) i; return l; }
  }
  return 0;
}

SplitNode *Split::build(int k, int w, int h) {
  SplitNode *n = new SplitNode();
  if (k <= 1) return n;
  int ka = k / 2; if (ka < 1) ka = 1;
  n->dir = (w >= h) ? 'V' : 'H';
  n->ratio = (float) ka / (float) k;
  n->a = build(ka, n->dir == 'V' ? (int) (w * n->ratio) : w, n->dir == 'V' ? h : (int) (h * n->ratio));
  n->b = build(k - ka, n->dir == 'V' ? w - (int) (w * n->ratio) : w, n->dir == 'V' ? h : h - (int) (h * n->ratio));
  n->a->parent = n; n->b->parent = n;
  return n;
}

void Split::saveGeom(LainWMWindow *w) {
  for (size_t i = 0; i < saved.size(); i++) if (saved[i].w == w) return;
  Geom g = { w, w->getXFrame(), w->getYFrame(), w->getWidth(), w->getHeight() };
  saved.push_back(g);
}
void Split::restoreGeom(LainWMWindow *w) {
  for (size_t i = 0; i < saved.size(); i++) if (saved[i].w == w) {
    Geom g = saved[i]; saved.erase(saved.begin() + i);
    w->configure(g.x, g.y, g.wd, g.ht);
    return;
  }
}

static void gatherWins(std::vector<SplitNode *> &lv, std::vector<LainWMWindow *> &out) {
  for (size_t i = 0; i < lv.size(); i++)
    for (size_t j = 0; j < lv[i]->wins.size(); j++) out.push_back(lv[i]->wins[j]);
}

void Split::autoRebuild(int ws) {
  WS &s = W(ws);
  std::vector<SplitNode *> lv; leaves(s.root, lv);
  std::vector<LainWMWindow *> wl; gatherWins(lv, wl);
  destroyGutters(s.root); freeTree(s.root);
  int uw, uh, ux, uy; usable(&ux, &uy, &uw, &uh);
  int k = (int) wl.size(); if (k < 2) k = 2;
  s.root = build(k, uw, uh);
  s.cur = 0;
  std::vector<SplitNode *> nl; leaves(s.root, nl);
  for (size_t i = 0; i < wl.size(); i++) { nl[i]->wins.push_back(wl[i]); wl[i]->setTiled(True); }
  s.cur = nl[0];
}

void Split::activate(int ws) {
  WS &s = W(ws);
  if (s.root) return;
  s.autom = true;
  s.root = new SplitNode();
  Workspace *wk = scr->getWorkspace(ws);
  int n = wk->getCount();
  for (int i = 0; i < n; i++) {
    LainWMWindow *w = wk->getWindow(i);
    if (tileable(w)) { saveGeom(w); s.root->wins.push_back(w); w->setTiled(True); }
  }
  autoRebuild(ws);
  grabKeys(true);
  apply(ws);
}

void Split::deactivate(int ws) {
  WS &s = W(ws);
  if (!s.root) return;
  std::vector<SplitNode *> lv; leaves(s.root, lv);
  std::vector<LainWMWindow *> wl; gatherWins(lv, wl);
  for (size_t i = 0; i < wl.size(); i++) { wl[i]->setTiled(False); restoreGeom(wl[i]); }
  destroyGutters(s.root); freeTree(s.root);
  s.root = 0; s.cur = 0;
  if (!anyActive()) grabKeys(false);
}

void Split::toggle() {
  int ws = curWs();
  if (isActive(ws)) deactivate(ws); else activate(ws);
}

void Split::splitLeaf(SplitNode *leaf, char dir) {
  if (!leaf || leaf->dir) return;
  SplitNode *a = new SplitNode(), *b = new SplitNode();
  a->wins.swap(leaf->wins);
  a->parent = leaf; b->parent = leaf;
  leaf->dir = dir; leaf->ratio = 0.5f; leaf->a = a; leaf->b = b;
}

void Split::removeLeaf(SplitNode *leaf) {
  int ws = curWs(); WS &s = W(ws);
  if (!leaf || leaf->dir || !leaf->parent) return;
  SplitNode *p = leaf->parent, *sib = (p->a == leaf) ? p->b : p->a;
  SplitNode *t = sib; while (t->dir) t = t->a;
  for (size_t i = 0; i < leaf->wins.size(); i++) t->wins.push_back(leaf->wins[i]);
  leaf->wins.clear();
  SplitNode *gp = p->parent;
  sib->parent = gp;
  if (gp) { if (gp->a == p) gp->a = sib; else gp->b = sib; } else s.root = sib;
  if (p->gutter != None) { XDestroyWindow(dpy, p->gutter); p->gutter = None; }
  p->a = p->b = 0; delete p; delete leaf;
  s.cur = t;
}

void Split::windowAdded(LainWMWindow *w, int ws) {
  if (!tileable(w)) return;
  int found = -1;
  SplitNode *n = findWin(w, &found);
  if (n && found == ws) {
    n->wins.erase(std::find(n->wins.begin(), n->wins.end(), w));
    n->wins.insert(n->wins.begin(), w);
    schedule(); return;
  }
  if (n) { n->wins.erase(std::find(n->wins.begin(), n->wins.end(), w)); w->setTiled(False); }
  if (!isActive(ws)) return;
  WS &s = W(ws);
  std::vector<SplitNode *> lv; leaves(s.root, lv);
  SplitNode *dst = 0;
  for (size_t i = 0; i < lv.size() && !dst; i++) if (lv[i]->wins.empty()) dst = lv[i];
  saveGeom(w);
  if (!dst && s.autom) {
    lv.back()->wins.push_back(w);
    w->setTiled(True);
    autoRebuild(ws);
  } else {
    if (!dst) dst = (s.cur && !s.cur->dir) ? s.cur : lv[0];
    dst->wins.insert(dst->wins.begin(), w);
    w->setTiled(True);
  }
  schedule();
}

void Split::windowRemoved(LainWMWindow *w, int ws) {
  (void) ws;
  if (w->isIconic()) { schedule(); return; }
  forget(w);
}

void Split::forget(LainWMWindow *w) {
  for (size_t i = 0; i < saved.size(); i++) if (saved[i].w == w) { saved.erase(saved.begin() + i); break; }
  int ws = -1;
  SplitNode *n = findWin(w, &ws);
  if (!n) return;
  n->wins.erase(std::find(n->wins.begin(), n->wins.end(), w));
  w->setTiled(False);
  WS &s = W(ws);
  if (s.autom) {
    std::vector<SplitNode *> lv; leaves(s.root, lv);
    size_t cnt = 0; for (size_t i = 0; i < lv.size(); i++) cnt += lv[i]->wins.size();
    if (lv.size() > 2 && lv.size() > cnt) autoRebuild(ws);
  }
  schedule();
}

void Split::focused(LainWMWindow *w) {
  if (!w || !w->isTiled()) return;
  int ws = -1; SplitNode *n = findWin(w, &ws);
  if (!n) return;
  W(ws).cur = n;
  if (n->wins.size() > 1 && n->wins[0] != w) {
    n->wins.erase(std::find(n->wins.begin(), n->wins.end(), w));
    n->wins.insert(n->wins.begin(), w);
    schedule();
  }
}

void Split::workspaceChanged(int from, int to) {
  if (from >= 0 && from < (int) wss.size()) gutterShow(wss[from].root, false);
  if (to >= 0 && to < (int) wss.size() && wss[to].root) { gutterShow(wss[to].root, true); schedule(); }
}

void Split::settle(LainWMWindow *w) { if (w && w->isTiled()) schedule(); }

void Split::usable(int *x, int *y, int *w, int *h) {
  int mx, my; unsigned int mw, mh;
  scr->getMonitorGeometry(0, 0, &mx, &my, &mw, &mh);
  int th = 0;
  if (!scr->doFullMax()) th = (int) scr->getToolbar()->getExposedHeight() + (int) scr->getBorderWidth();
  *x = mx; *y = my; *w = (int) mw; *h = (int) mh - th;
  switch (scr->getToolbarPlacement()) {
  case Toolbar::TopLeft: case Toolbar::TopCenter: case Toolbar::TopRight: *y += th; break;
  default: break;
  }
}

void Split::layout(SplitNode *n, int x, int y, int w, int h) {
  n->x = x; n->y = y; n->w = w; n->h = h;
  if (!n->dir) return;
  if (n->ratio < 0.1f) n->ratio = 0.1f;
  if (n->ratio > 0.9f) n->ratio = 0.9f;
  if (n->dir == 'V') {
    int av = w - GUT, aw = (int) (av * n->ratio);
    layout(n->a, x, y, aw, h);
    layout(n->b, x + aw + GUT, y, av - aw, h);
  } else {
    int av = h - GUT, ah = (int) (av * n->ratio);
    layout(n->a, x, y, w, ah);
    layout(n->b, x, y + ah + GUT, w, av - ah);
  }
}

void Split::setGutter(SplitNode *n) {
  if (n->gutter != None) return;
  XSetWindowAttributes at; memset(&at, 0, sizeof at);
  at.override_redirect = True;
  at.background_pixel = 0x0b0b0f;
  at.border_pixel = 0x5a5f6e;
  at.cursor = (n->dir == 'V') ? curH : curV;
  at.event_mask = ButtonPressMask | ButtonReleaseMask | PointerMotionMask;
  n->gutter = XCreateWindow(dpy, scr->getRootWindow(), 0, 0, 2, 2, 1, CopyFromParent, InputOutput,
                            CopyFromParent, CWOverrideRedirect | CWBackPixel | CWBorderPixel | CWCursor | CWEventMask, &at);
}

void Split::gutterShow(SplitNode *n, bool show) {
  if (!n || !n->dir) return;
  if (show) { setGutter(n); XMapWindow(dpy, n->gutter); }
  else if (n->gutter != None) XUnmapWindow(dpy, n->gutter);
  gutterShow(n->a, show); gutterShow(n->b, show);
}

static void placeGutters(Display *dpy, SplitNode *n) {
  if (!n || !n->dir) return;
  if (n->gutter != None) {

    if (n->dir == 'V') XMoveResizeWindow(dpy, n->gutter, n->a->x + n->a->w, n->y, GUT - 2, n->h > 2 ? n->h - 2 : 1);
    else XMoveResizeWindow(dpy, n->gutter, n->x, n->a->y + n->a->h, n->w > 2 ? n->w - 2 : 1, GUT - 2);
  }
  placeGutters(dpy, n->a); placeGutters(dpy, n->b);
}

void Split::apply(int ws) {
  WS &s = W(ws);
  if (!s.root) return;
  int ux, uy, uw, uh; usable(&ux, &uy, &uw, &uh);
  layout(s.root, ux, uy, uw, uh);
  std::vector<SplitNode *> lv; leaves(s.root, lv);
  int bw = (int) scr->getBorderWidth();
  for (size_t i = 0; i < lv.size(); i++) {
    SplitNode *l = lv[i];
    LainWMWindow *top = 0;
    for (size_t j = 0; j < l->wins.size(); j++) {
      LainWMWindow *w = l->wins[j];
      if (w->isIconic()) continue;
      if (w->isFullscreen()) continue;
      if (!top) top = w;
      int fx = l->x + bw, fy = l->y + bw, fw = l->w - 2 * bw, fh = l->h - 2 * bw;
      if (fw < 20) fw = 20;
      if (fh < 20) fh = 20;
      if (w->isShaded()) continue;
      if (w->getXFrame() != fx || w->getYFrame() != fy || (int) w->getWidth() != fw || (int) w->getHeight() != fh)
        w->configure(fx, fy, (unsigned) fw, (unsigned) fh);
    }
    if (top && l->wins.size() > 1 && ws == curWs()) scr->getWorkspace(ws)->raiseWindow(top);
  }
  if (ws == curWs()) { gutterShow(s.root, true); placeGutters(dpy, s.root); }
  XFlush(dpy);
}

SplitNode *Split::currentLeaf(int ws) {
  WS &s = W(ws);
  if (!s.root) return 0;
  LainWMWindow *f = scr->getLainWM()->getFocusedWindow();
  if (f && f->isTiled()) { SplitNode *l = leafOf(s.root, f); if (l) { s.cur = l; return l; } }
  std::vector<SplitNode *> lv; leaves(s.root, lv);
  if (s.cur && std::find(lv.begin(), lv.end(), s.cur) != lv.end()) return s.cur;
  s.cur = lv[0];
  return s.cur;
}

void Split::focusLeaf(SplitNode *l) {
  if (!l) return;
  int ws = curWs(); W(ws).cur = l;
  for (size_t j = 0; j < l->wins.size(); j++) {
    LainWMWindow *w = l->wins[j];
    if (w->isIconic()) continue;
    scr->getWorkspace(ws)->raiseWindow(w);
    w->setInputFocus();
    return;
  }
}

SplitNode *Split::neighbour(SplitNode *from, int dx, int dy, std::vector<SplitNode *> &all) {
  SplitNode *best = 0; long bd = 0;
  for (size_t i = 0; i < all.size(); i++) {
    SplitNode *c = all[i]; if (c == from) continue;
    long d = 0; bool ok = false;
    int ox = std::min(from->x + from->w, c->x + c->w) - std::max(from->x, c->x);
    int oy = std::min(from->y + from->h, c->y + c->h) - std::max(from->y, c->y);
    if (dx > 0 && c->x >= from->x + from->w && oy > 0) { ok = true; d = c->x - (from->x + from->w); }
    if (dx < 0 && c->x + c->w <= from->x && oy > 0) { ok = true; d = from->x - (c->x + c->w); }
    if (dy > 0 && c->y >= from->y + from->h && ox > 0) { ok = true; d = c->y - (from->y + from->h); }
    if (dy < 0 && c->y + c->h <= from->y && ox > 0) { ok = true; d = from->y - (c->y + c->h); }
    if (!ok) continue;
    d = d * 4096 + labs((long) (c->x + c->w / 2 - from->x - from->w / 2)) + labs((long) (c->y + c->h / 2 - from->y - from->h / 2));
    if (!best || d < bd) { best = c; bd = d; }
  }
  return best;
}

void Split::moveFocused(int dx, int dy) {
  int ws = curWs(); WS &s = W(ws);
  LainWMWindow *w = scr->getLainWM()->getFocusedWindow();
  if (!w || !w->isTiled()) return;
  SplitNode *from = leafOf(s.root, w); if (!from) return;
  std::vector<SplitNode *> lv; leaves(s.root, lv);
  SplitNode *to = neighbour(from, dx, dy, lv); if (!to) return;
  from->wins.erase(std::find(from->wins.begin(), from->wins.end(), w));
  LainWMWindow *t = 0;
  for (size_t j = 0; j < to->wins.size() && !t; j++) if (!to->wins[j]->isIconic()) t = to->wins[j];
  if (t) {
    to->wins.erase(std::find(to->wins.begin(), to->wins.end(), t));
    from->wins.insert(from->wins.begin(), t);
  }
  to->wins.insert(to->wins.begin(), w);
  s.cur = to;
  apply(ws);
  scr->getWorkspace(ws)->raiseWindow(w);
  w->setInputFocus();
}

void Split::resizeFocused(int dx, int dy) {
  int ws = curWs(); WS &s = W(ws);
  SplitNode *l = currentLeaf(ws); if (!l) return;
  char want = dx ? 'V' : 'H';
  for (SplitNode *p = l->parent; p; p = p->parent)
    if (p->dir == want) {
      p->ratio += RSTEP * (float) (dx + dy);
      if (p->ratio < 0.1f) p->ratio = 0.1f;
      if (p->ratio > 0.9f) p->ratio = 0.9f;
      s.autom = false;
      apply(ws);
      return;
    }
}

void Split::grabKeys(bool on) {
  if (grabbed == on) return;
  grabbed = on;
  static const unsigned lk[4] = { 0, LockMask, Mod2Mask, LockMask | Mod2Mask };
  static const KeySym ks[] = { XK_Left, XK_Right, XK_Up, XK_Down, XK_plus, XK_equal, XK_KP_Add,
                               XK_minus, XK_underscore, XK_KP_Subtract, XK_h, XK_v, XK_s, XK_l, XK_a, 0 };
  static const unsigned mods[] = { Mod4Mask, Mod4Mask | ShiftMask, Mod4Mask | ControlMask, Mod4Mask | Mod1Mask };
  for (int i = 0; ks[i]; i++) {
    KeyCode kc = XKeysymToKeycode(dpy, ks[i]);
    if (!kc) continue;
    for (int m = 0; m < 4; m++) for (int j = 0; j < 4; j++) {
      if (on) XGrabKey(dpy, kc, mods[m] | lk[j], scr->getRootWindow(), True, GrabModeAsync, GrabModeAsync);
      else XUngrabKey(dpy, kc, mods[m] | lk[j], scr->getRootWindow());
    }
  }
}

static bool inSet(KeySym k, const KeySym *set) { for (int i = 0; set[i]; i++) if (set[i] == k) return true; return false; }

bool Split::handleKey(XKeyEvent *e) {
  if (e->type != KeyPress) return false;
  unsigned st = e->state & ~(LockMask | Mod2Mask);
  if (!(st & Mod4Mask)) return false;
  unsigned m = st & (ShiftMask | ControlMask | Mod1Mask);
  KeySym k0 = XKeycodeToKeysym(dpy, (KeyCode) e->keycode, 0), k1 = XKeycodeToKeysym(dpy, (KeyCode) e->keycode, 1);
  int ws = curWs();

  if (k0 == XK_End && m == 0) { toggle(); return true; }
  if (!isActive(ws)) return false;
  static const KeySym plus[] = { XK_plus, XK_equal, XK_KP_Add, 0 };
  static const KeySym minus[] = { XK_minus, XK_underscore, XK_KP_Subtract, 0 };
  WS &s = W(ws);

  if ((m == 0 || m == ShiftMask) && (inSet(k0, plus) || inSet(k1, plus))) {
    SplitNode *l = currentLeaf(ws);
    if (l) { splitLeaf(l, l->w >= l->h ? 'V' : 'H'); s.autom = false; apply(ws); }
    return true;
  }
  if ((m == 0 || m == ShiftMask) && (inSet(k0, minus) || inSet(k1, minus))) {
    SplitNode *l = currentLeaf(ws);
    if (l) { removeLeaf(l); s.autom = false; apply(ws); }
    return true;
  }
  int dx = 0, dy = 0;
  if (k0 == XK_Left) dx = -1; else if (k0 == XK_Right) dx = 1; else if (k0 == XK_Up) dy = -1; else if (k0 == XK_Down) dy = 1;
  if (dx || dy) {
    if (m == 0) {
      SplitNode *l = currentLeaf(ws);
      std::vector<SplitNode *> lv; leaves(s.root, lv);
      SplitNode *n = l ? neighbour(l, dx, dy, lv) : 0;
      if (n) focusLeaf(n);
    } else if (m == ShiftMask) moveFocused(dx, dy);
    else if (m == ControlMask) resizeFocused(dx, dy);
    return true;
  }
  if (m == Mod1Mask) {
    SplitNode *l = currentLeaf(ws);
    if (k0 == XK_h && l) { splitLeaf(l, 'H'); s.autom = false; apply(ws); return true; }
    if (k0 == XK_v && l) { splitLeaf(l, 'V'); s.autom = false; apply(ws); return true; }
    if (k0 == XK_a) { s.autom = true; autoRebuild(ws); apply(ws); return true; }
    if (k0 == XK_s) { saveLayout(); return true; }
    if (k0 == XK_l) { loadLayout(); return true; }
  }
  return false;
}

bool Split::handleEvent(XEvent *e) {
  if (e->type != ButtonPress && e->type != ButtonRelease && e->type != MotionNotify) return false;
  Window win = e->xany.window;
  int ws = curWs();
  if (!isActive(ws)) return false;
  WS &s = W(ws);
  if (e->type == ButtonPress) {
    std::vector<SplitNode *> st; st.push_back(s.root);
    while (!st.empty()) {
      SplitNode *n = st.back(); st.pop_back();
      if (!n || !n->dir) continue;
      if (n->gutter == win) {
        if (e->xbutton.button != Button1) return true;
        drag = n; s.autom = false;
        XGrabPointer(dpy, win, False, ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync,
                     None, n->dir == 'V' ? curH : curV, CurrentTime);
        return true;
      }
      st.push_back(n->a); st.push_back(n->b);
    }
    return false;
  }
  if (!drag) return false;
  if (e->type == ButtonRelease) { XUngrabPointer(dpy, CurrentTime); drag = 0; return true; }

  if (drag->dir == 'V') drag->ratio = (float) (e->xmotion.x_root - drag->x - GUT / 2) / (float) (drag->w - GUT);
  else drag->ratio = (float) (e->xmotion.y_root - drag->y - GUT / 2) / (float) (drag->h - GUT);
  if (drag->ratio < 0.1f) drag->ratio = 0.1f;
  if (drag->ratio > 0.9f) drag->ratio = 0.9f;
  apply(ws);
  return true;
}

std::string Split::dump(SplitNode *n) {
  if (!n->dir) return "L";
  char b[40]; snprintf(b, sizeof b, "%c %.3f ", n->dir, n->ratio);
  return std::string(b) + dump(n->a) + " " + dump(n->b);
}

SplitNode *Split::parse(const char *&p) {
  while (*p == ' ') p++;
  SplitNode *n = new SplitNode();
  if (*p == 'L') { p++; return n; }
  if (*p != 'V' && *p != 'H') { delete n; return 0; }
  n->dir = *p++;
  char *end; n->ratio = (float) strtod(p, &end);
  if (end == p) { delete n; return 0; }
  p = end;
  n->a = parse(p); n->b = n->a ? parse(p) : 0;
  if (!n->a || !n->b) { freeTree(n); return 0; }
  n->a->parent = n; n->b->parent = n;
  return n;
}

static std::string layoutPath(bool mk) {
  const char *h = getenv("HOME"); if (!h) h = ".";
  std::string d = std::string(h) + "/.config";
  if (mk) { mkdir(d.c_str(), 0755); d += "/lainwm"; mkdir(d.c_str(), 0755); d += "/layouts"; mkdir(d.c_str(), 0755); }
  else d += "/lainwm/layouts";
  return d + "/default";
}

void Split::saveLayout() {
  int ws = curWs(); if (!isActive(ws)) return;
  FILE *f = fopen(layoutPath(true).c_str(), "w");
  if (!f) return;
  fprintf(f, "%s\n", dump(W(ws).root).c_str());
  fclose(f);
}

void Split::loadLayout() {
  int ws = curWs(); if (!isActive(ws)) return;
  FILE *f = fopen(layoutPath(false).c_str(), "r");
  if (!f) return;
  char buf[2048]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
  const char *p = buf;
  SplitNode *root = parse(p);
  if (!root) return;
  WS &s = W(ws);
  std::vector<SplitNode *> old; leaves(s.root, old);
  std::vector<LainWMWindow *> wl; gatherWins(old, wl);
  destroyGutters(s.root); freeTree(s.root);
  s.root = root; s.autom = false;
  std::vector<SplitNode *> nl; leaves(root, nl);
  for (size_t i = 0; i < wl.size(); i++) nl[i < nl.size() ? i : nl.size() - 1]->wins.push_back(wl[i]);
  s.cur = nl[0];
  apply(ws);
}
