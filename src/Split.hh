#ifndef   __Split_hh
#define   __Split_hh

#include <X11/Xlib.h>
#include <vector>
#include <string>
#include "Timer.hh"

class BScreen;
class LainWMWindow;

struct SplitNode {
  SplitNode *a, *b, *parent;
  char dir;
  float ratio;
  std::vector<LainWMWindow *> wins;
  int x, y, w, h;
  Window gutter;
  SplitNode() : a(0), b(0), parent(0), dir(0), ratio(0.5f), x(0), y(0), w(0), h(0), gutter(None) {}
};

class Split : public TimeoutHandler {
public:
  explicit Split(BScreen *s);
  ~Split();

  void windowAdded(LainWMWindow *w, int ws);
  void windowRemoved(LainWMWindow *w, int ws);
  void forget(LainWMWindow *w);
  void focused(LainWMWindow *w);
  void workspaceChanged(int from, int to);
  void settle(LainWMWindow *w);
  bool handleKey(XKeyEvent *e);
  bool handleEvent(XEvent *e);
  bool isActive(int ws) const;
  virtual void timeout(void);

private:
  struct WS { SplitNode *root; bool autom; SplitNode *cur; WS() : root(0), autom(true), cur(0) {} };
  struct Geom { LainWMWindow *w; int x, y; unsigned int wd, ht; };

  BScreen *scr;
  Display *dpy;
  BTimer *tm;
  std::vector<WS> wss;
  std::vector<Geom> saved;
  Cursor curH, curV;
  SplitNode *drag;
  bool grabbed;

  int curWs() const;
  WS &W(int ws);
  bool tileable(LainWMWindow *w) const;

  void toggle();
  void activate(int ws);
  void deactivate(int ws);
  SplitNode *build(int k, int w, int h);
  void freeTree(SplitNode *n);
  void splitLeaf(SplitNode *leaf, char dir);
  void removeLeaf(SplitNode *leaf);
  void leaves(SplitNode *n, std::vector<SplitNode *> &out);
  SplitNode *leafOf(SplitNode *root, LainWMWindow *w);
  SplitNode *findWin(LainWMWindow *w, int *ws);
  void autoRebuild(int ws);
  std::string dump(SplitNode *n);
  SplitNode *parse(const char *&p);

  SplitNode *currentLeaf(int ws);
  void focusLeaf(SplitNode *l);
  void moveFocused(int dx, int dy);
  void resizeFocused(int dx, int dy);
  SplitNode *neighbour(SplitNode *from, int dx, int dy, std::vector<SplitNode *> &all);
  void saveGeom(LainWMWindow *w);
  void restoreGeom(LainWMWindow *w);

  void usable(int *x, int *y, int *w, int *h);
  void layout(SplitNode *n, int x, int y, int w, int h);
  void apply(int ws);
  void gutterShow(SplitNode *n, bool show);
  void schedule();
  void saveLayout();
  void loadLayout();
  void grabKeys(bool on);
  void setGutter(SplitNode *n);
  void destroyGutters(SplitNode *n);
  bool anyActive() const;
};

#endif
