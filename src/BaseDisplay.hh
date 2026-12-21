// i18n.hh for LainWM - an X11 Window manager
// Copyright (c) 2001 - 2003 Chris Gilbert (neovanglistaa@hotmail.com)
// Original Blackbox Code - Copyright (c) 1997 - 2000 Brad Hughes (bhughes@tcac.net)
//
// Permission is hereby granted, free of charge, to any person obtaining a
// copy of this software and associated documentation files (the "Software"),
// to deal in the Software without restriction, including without limitation
// the rights to use, copy, modify, merge, publish, distribute, sublicense,
// and/or sell copies of the Software, and to permit persons to whom the
// Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
// THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
// FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
// DEALINGS IN THE SOFTWARE.

#ifndef   __BaseDisplay_hh
#define   __BaseDisplay_hh

#include <X11/Xlib.h>
#include <X11/Xatom.h>

class BaseDisplay;
class ScreenInfo;

#include "LinkedList.hh"
#include "Timer.hh"

#define AttribShaded      (1l << 0)
#define AttribMaxHoriz    (1l << 1)
#define AttribMaxVert     (1l << 2)
#define AttribOmnipresent (1l << 3)
#define AttribWorkspace   (1l << 4)
#define AttribStack       (1l << 5)
#define AttribDecoration  (1l << 6)

#define StackTop          (0)
#define StackNormal       (1)
#define StackBottom       (2)

#define DecorNone         (0)
#define DecorNormal       (1)
#define DecorTiny         (2)
#define DecorTool         (3)

typedef struct _lainwm_hints {
  unsigned long flags, attrib, workspace, stack, decoration;
} LainWMHints;

typedef struct _lainwm_attributes {
  unsigned long flags, attrib, workspace, stack;
  int premax_x, premax_y;
  unsigned int premax_w, premax_h;
} LainWMAttributes;

#define PropLainWMHintsElements      (5)
#define PropLainWMAttributesElements (8)

#ifndef    __EMX__
void bexec(const char *, char *);
#endif

char *bstrdup(const char *);
template <typename Z> inline Z min(Z a, Z b) { return ((a < b) ? a : b); }
template <typename Z> inline Z max(Z a, Z b) { return ((a > b) ? a : b); }

class BaseDisplay {
private:
  struct cursor {
    Cursor session, move, ll_angle, lr_angle;
  } cursor;

  struct shape {
    Bool extensions;
    int event_basep, error_basep;
  } shape;

  Atom xa_wm_colormap_windows, xa_wm_protocols, xa_wm_state,
    xa_wm_delete_window, xa_wm_take_focus, xa_wm_change_state,
    motif_wm_hints;

  Atom lainwm_attributes, lainwm_change_attributes, lainwm_hints;

  Atom lainwm_structure_messages, lainwm_notify_startup,
    lainwm_notify_window_add, lainwm_notify_window_del,
    lainwm_notify_window_focus, lainwm_notify_current_workspace,
    lainwm_notify_workspace_count, lainwm_notify_window_raise,
    lainwm_notify_window_lower;

  Atom lainwm_change_workspace, lainwm_change_window_focus,
    lainwm_cycle_window_focus;

#ifdef    NEWWMSPEC

  Atom net_supported, net_client_list, net_client_list_stacking,
    net_number_of_desktops, net_desktop_geometry, net_desktop_viewport,
    net_current_desktop, net_desktop_names, net_active_window, net_workarea,
    net_supporting_wm_check, net_virtual_roots;

  Atom net_close_window, net_wm_moveresize;

  Atom net_properties, net_wm_name, net_wm_desktop, net_wm_window_type,
    net_wm_state, net_wm_strut, net_wm_icon_geometry, net_wm_icon, net_wm_pid,
    net_wm_handled_icons;

  Atom net_wm_ping;

#endif

  Bool _startup, _shutdown;
  Display *display;
  LinkedList<ScreenInfo> *screenInfoList;
  LinkedList<BTimer> *timerList;

  char *display_name, *application_name;
  int number_of_screens, server_grabs, colors_per_channel;

protected:

  virtual void process_event(XEvent *) = 0;

public:
  BaseDisplay(char *, char * = 0);
  virtual ~BaseDisplay(void);

  inline const Atom &getWMChangeStateAtom(void) const
    { return xa_wm_change_state; }
  inline const Atom &getWMStateAtom(void) const
    { return xa_wm_state; }
  inline const Atom &getWMDeleteAtom(void) const
    { return xa_wm_delete_window; }
  inline const Atom &getWMProtocolsAtom(void) const
    { return xa_wm_protocols; }
  inline const Atom &getWMTakeFocusAtom(void) const
    { return xa_wm_take_focus; }
  inline const Atom &getWMColormapAtom(void) const
    { return xa_wm_colormap_windows; }
  inline const Atom &getMotifWMHintsAtom(void) const
    { return motif_wm_hints; }

  inline const Atom &getLainWMHintsAtom(void) const
    { return lainwm_hints;}

  inline const Atom &getLainWMAttributesAtom(void) const
    { return lainwm_attributes; }
  inline const Atom &getLainWMChangeAttributesAtom(void) const
    { return lainwm_change_attributes; }

  inline const Atom &getLainWMStructureMessagesAtom(void) const
    { return lainwm_structure_messages; }

  inline const Atom &getLainWMNotifyStartupAtom(void) const
    { return lainwm_notify_startup; }
  inline const Atom &getLainWMNotifyWindowAddAtom(void) const
    { return lainwm_notify_window_add; }
  inline const Atom &getLainWMNotifyWindowDelAtom(void) const
    { return lainwm_notify_window_del; }
  inline const Atom &getLainWMNotifyWindowFocusAtom(void) const
    { return lainwm_notify_window_focus; }
  inline const Atom &getLainWMNotifyCurrentWorkspaceAtom(void) const
    { return lainwm_notify_current_workspace; }
  inline const Atom &getLainWMNotifyWorkspaceCountAtom(void) const
    { return lainwm_notify_workspace_count; }
  inline const Atom &getLainWMNotifyWindowRaiseAtom(void) const
    { return lainwm_notify_window_raise; }
  inline const Atom &getLainWMNotifyWindowLowerAtom(void) const
    { return lainwm_notify_window_lower; }

  inline const Atom &getLainWMChangeWorkspaceAtom(void) const
    { return lainwm_change_workspace; }
  inline const Atom &getLainWMChangeWindowFocusAtom(void) const
    { return lainwm_change_window_focus; }
  inline const Atom &getLainWMCycleWindowFocusAtom(void) const
    { return lainwm_cycle_window_focus; }

#ifdef    NEWWMSPEC

  inline const Atom &getNETSupportedAtom(void) const
    { return net_supported; }
  inline const Atom &getNETClientListAtom(void) const
    { return net_client_list; }
  inline const Atom &getNETClientListStackingAtom(void) const
    { return net_client_list_stacking; }
  inline const Atom &getNETNumberOfDesktopsAtom(void) const
    { return net_number_of_desktops; }
  inline const Atom &getNETDesktopGeometryAtom(void) const
    { return net_desktop_geometry; }
  inline const Atom &getNETDesktopViewportAtom(void) const
    { return net_desktop_viewport; }
  inline const Atom &getNETCurrentDesktopAtom(void) const
    { return net_current_desktop; }
  inline const Atom &getNETDesktopNamesAtom(void) const
    { return net_desktop_names; }
  inline const Atom &getNETActiveWindowAtom(void) const
    { return net_active_window; }
  inline const Atom &getNETWorkareaAtom(void) const
    { return net_workarea; }
  inline const Atom &getNETSupportingWMCheckAtom(void) const
    { return net_supporting_wm_check; }
  inline const Atom &getNETVirtualRootsAtom(void) const
    { return net_virtual_roots; }

  inline const Atom &getNETCloseWindowAtom(void) const
    { return net_close_window; }
  inline const Atom &getNETWMMoveResizeAtom(void) const
    { return net_wm_moveresize; }

  inline const Atom &getNETPropertiesAtom(void) const
    { return net_properties; }
  inline const Atom &getNETWMNameAtom(void) const
    { return net_wm_name; }
  inline const Atom &getNETWMDesktopAtom(void) const
    { return net_wm_desktop; }
  inline const Atom &getNETWMWindowTypeAtom(void) const
    { return net_wm_window_type; }
  inline const Atom &getNETWMStateAtom(void) const
    { return net_wm_state; }
  inline const Atom &getNETWMStrutAtom(void) const
    { return net_wm_strut; }
  inline const Atom &getNETWMIconGeometryAtom(void) const
    { return net_wm_icon_geometry; }
  inline const Atom &getNETWMIconAtom(void) const
    { return net_wm_icon; }
  inline const Atom &getNETWMPidAtom(void) const
    { return net_wm_pid; }
  inline const Atom &getNETWMHandledIconsAtom(void) const
    { return net_wm_handled_icons; }

  inline const Atom &getNETWMPingAtom(void) const
    { return net_wm_ping; }

#endif

  inline ScreenInfo *getScreenInfo(int s)
    { return (ScreenInfo *) screenInfoList->find(s); }

  inline const Bool &hasShapeExtensions(void) const
    { return shape.extensions; }
  inline const Bool &doShutdown(void) const
    { return _shutdown; }
  inline const Bool &isStartup(void) const
    { return _startup; }

  inline const Cursor &getSessionCursor(void) const
    { return cursor.session; }
  inline const Cursor &getMoveCursor(void) const
    { return cursor.move; }
  inline const Cursor &getLowerLeftAngleCursor(void) const
    { return cursor.ll_angle; }
  inline const Cursor &getLowerRightAngleCursor(void) const
    { return cursor.lr_angle; }

  inline Display *getXDisplay(void) { return display; }

  inline const char *getXDisplayName(void) const
    { return (const char *) display_name; }
  inline const char *getApplicationName(void) const
    { return (const char *) application_name; }

  inline const int &getNumberOfScreens(void) const
    { return number_of_screens; }
  inline const int &getShapeEventBase(void) const
    { return shape.event_basep; }

  inline void shutdown(void) { _shutdown = True; }
  inline void run(void) { _startup = _shutdown = False; }

  const Bool validateWindow(Window);

  void grab(void);
  void ungrab(void);
  void eventLoop(void);
  void addTimer(BTimer *);
  void removeTimer(BTimer *);

  virtual Bool handleSignal(int) = 0;
};

class ScreenInfo {
private:
  BaseDisplay *basedisplay;
  Visual *visual;
  Window root_window;
  Colormap colormap;

  int depth, screen_number;
  unsigned int width, height;

public:
  ScreenInfo(BaseDisplay *, int);

  inline BaseDisplay *getBaseDisplay(void) { return basedisplay; }

  inline Visual *getVisual(void) { return visual; }
  inline const Window &getRootWindow(void) const { return root_window; }
  inline const Colormap &getColormap(void) const { return colormap; }

  inline const int &getDepth(void) const { return depth; }
  inline const int &getScreenNumber(void) const { return screen_number; }

  inline const unsigned int &getWidth(void) const { return width; }
  inline const unsigned int &getHeight(void) const { return height; }
};

#endif
