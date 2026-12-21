#ifndef LAINWM_MODERN_EWMH_HH
#define LAINWM_MODERN_EWMH_HH

#include <X11/Xlib.h>
#include <vector>

struct LainWMMonitor {
  int x, y;
  unsigned int width, height;
};

class ModernEwmh {
private:
  Display *display;
  Window root, check_window;
  Atom net_supported, net_supporting_wm_check, net_wm_name;
  Atom net_client_list, net_client_list_stacking;
  Atom net_number_of_desktops, net_desktop_geometry;
  Atom net_desktop_viewport, net_current_desktop, net_workarea;
  Atom net_active_window, net_close_window, net_current_desktop_msg;
  Atom net_wm_desktop, net_wm_state, net_wm_allowed_actions;
  Atom utf8_string, net_wm_window_type, net_wm_window_type_normal;
  Atom net_wm_state_max_vert, net_wm_state_max_horz, net_wm_state_shaded;
  Atom net_wm_state_sticky, net_wm_state_hidden, net_wm_state_focused;
  Atom net_wm_state_fullscreen, net_frame_extents;
  Atom type_dialog, type_utility, type_splash, type_dock, type_toolbar, type_menu;
  Atom type_dropdown, type_popup, type_tooltip, type_notification, type_combo, type_dnd;
  std::vector<Window> clients;
  std::vector<LainWMMonitor> monitors;
  unsigned int desktop_count;
  unsigned int current_desktop;
  int randr_event_base;

  void setCardinal(Window, Atom, unsigned long);
  void setCardinals(Window, Atom, const unsigned long *, int);
  void setWindowProperty(Window, Atom, Window);
  void setAtomList(Window, Atom, const Atom *, int);
  void setWindowList(Atom);
  void detectMonitors();

public:
  ModernEwmh();
  ~ModernEwmh();

  void initialize(Display *, Window, unsigned int, unsigned int, unsigned int);
  void shutdown();
  void addClient(Window);
  void removeClient(Window);
  void setActive(Window);
  void setDesktop(unsigned int);
  bool handleRandrEvent(XEvent *);

  enum StateKind { StateNone = 0, StateMaxVert, StateMaxHorz, StateShaded,
                   StateSticky, StateHidden };
  static const unsigned long AllDesktops = 0xFFFFFFFFul;
  void setWindowState(Window w, bool max_vert, bool max_horz, bool shaded,
                      bool sticky, bool hidden, bool focused,
                      bool fullscreen = false);
  void setWindowDesktop(Window w, unsigned long desktop);
  void setFrameExtents(Window w, unsigned long l, unsigned long r,
                       unsigned long t, unsigned long b);
  bool isFullscreenAtom(Atom a) const { return net_wm_state_fullscreen != None && a == net_wm_state_fullscreen; }
  bool clientWantsFullscreen(Window w);

  int windowTypeDecor(Window w);
  StateKind stateKind(Atom a) const;
  bool isStateMessage(Atom a) const { return net_wm_state != None && a == net_wm_state; }
  bool isActiveMessage(Atom a) const { return net_active_window != None && a == net_active_window; }
  bool isWmDesktopMessage(Atom a) const { return net_wm_desktop != None && a == net_wm_desktop; }
  void refreshMonitors();
  unsigned int getDesktop() const { return current_desktop; }
  bool handles(Atom) const;
  bool isCloseMessage(Atom a) const { return net_close_window != None && net_close_window == a; }
  bool isDesktopMessage(Atom a) const { return net_current_desktop_msg != None && net_current_desktop_msg == a; }
  Atom getCloseAtom() const { return net_close_window; }
  Atom getDesktopAtom() const { return net_current_desktop_msg; }
  const std::vector<LainWMMonitor> &getMonitors() const { return monitors; }
};

#endif
