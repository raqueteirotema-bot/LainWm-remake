#include "ModernEwmh.hh"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#ifdef HAVE_XINERAMA
#  include <X11/extensions/Xinerama.h>
#endif
#ifdef HAVE_XRANDR
#  include <X11/extensions/Xrandr.h>
#endif

ModernEwmh::ModernEwmh()
  : display(0), root(None), check_window(None), desktop_count(1),
    current_desktop(0), randr_event_base(-1) {}

ModernEwmh::~ModernEwmh() { shutdown(); }

void ModernEwmh::setCardinal(Window w, Atom property, unsigned long value) {
  XChangeProperty(display, w, property, XA_CARDINAL, 32, PropModeReplace,
                  (unsigned char *) &value, 1);
}

void ModernEwmh::setCardinals(Window w, Atom property,
                              const unsigned long *values, int count) {
  XChangeProperty(display, w, property, XA_CARDINAL, 32, PropModeReplace,
                  (unsigned char *) values, count);
}

void ModernEwmh::setWindowProperty(Window w, Atom property, Window value) {
  XChangeProperty(display, w, property, XA_WINDOW, 32, PropModeReplace,
                  (unsigned char *) &value, 1);
}

void ModernEwmh::setAtomList(Window w, Atom property, const Atom *values, int count) {
  XChangeProperty(display, w, property, XA_ATOM, 32, PropModeReplace,
                  (unsigned char *) values, count);
}

void ModernEwmh::setWindowList(Atom property) {
  if (clients.empty()) {
    XDeleteProperty(display, root, property);
    return;
  }
  XChangeProperty(display, root, property, XA_WINDOW, 32, PropModeReplace,
                  (unsigned char *) &clients[0], clients.size());
}

void ModernEwmh::detectMonitors() {
  monitors.clear();
#ifdef HAVE_XINERAMA
  int event_base, error_base;
  if (XineramaQueryExtension(display, &event_base, &error_base) &&
      XineramaIsActive(display)) {
    int count = 0;
    XineramaScreenInfo *info = XineramaQueryScreens(display, &count);
    for (int i = 0; info && i < count; ++i) {
      LainWMMonitor m;
      m.x = info[i].x_org;
      m.y = info[i].y_org;
      m.width = info[i].width;
      m.height = info[i].height;
      monitors.push_back(m);
    }
    if (info) XFree(info);
  }
#endif
  if (monitors.empty()) {
    XWindowAttributes a;
    XGetWindowAttributes(display, root, &a);
    LainWMMonitor m = { 0, 0, (unsigned int) a.width, (unsigned int) a.height };
    monitors.push_back(m);
  }
}

void ModernEwmh::initialize(Display *d, Window r, unsigned int width,
                            unsigned int height, unsigned int desktops) {
  display = d;
  root = r;
  desktop_count = desktops ? desktops : 1;
  current_desktop = 0;

  net_supported = XInternAtom(display, "_NET_SUPPORTED", False);
  net_supporting_wm_check = XInternAtom(display, "_NET_SUPPORTING_WM_CHECK", False);
  net_wm_name = XInternAtom(display, "_NET_WM_NAME", False);
  net_client_list = XInternAtom(display, "_NET_CLIENT_LIST", False);
  net_client_list_stacking = XInternAtom(display, "_NET_CLIENT_LIST_STACKING", False);
  net_number_of_desktops = XInternAtom(display, "_NET_NUMBER_OF_DESKTOPS", False);
  net_desktop_geometry = XInternAtom(display, "_NET_DESKTOP_GEOMETRY", False);
  net_desktop_viewport = XInternAtom(display, "_NET_DESKTOP_VIEWPORT", False);
  net_current_desktop = XInternAtom(display, "_NET_CURRENT_DESKTOP", False);
  net_workarea = XInternAtom(display, "_NET_WORKAREA", False);
  net_active_window = XInternAtom(display, "_NET_ACTIVE_WINDOW", False);
  net_close_window = XInternAtom(display, "_NET_CLOSE_WINDOW", False);
  net_current_desktop_msg = net_current_desktop;
  net_wm_desktop = XInternAtom(display, "_NET_WM_DESKTOP", False);
  net_wm_state = XInternAtom(display, "_NET_WM_STATE", False);
  net_wm_allowed_actions = XInternAtom(display, "_NET_WM_ALLOWED_ACTIONS", False);
  net_wm_window_type = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
  net_wm_window_type_normal = XInternAtom(display, "_NET_WM_WINDOW_TYPE_NORMAL", False);
  utf8_string = XInternAtom(display, "UTF8_STRING", False);
  net_wm_state_max_vert = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_VERT", False);
  net_wm_state_max_horz = XInternAtom(display, "_NET_WM_STATE_MAXIMIZED_HORZ", False);
  net_wm_state_shaded = XInternAtom(display, "_NET_WM_STATE_SHADED", False);
  net_wm_state_sticky = XInternAtom(display, "_NET_WM_STATE_STICKY", False);
  net_wm_state_hidden = XInternAtom(display, "_NET_WM_STATE_HIDDEN", False);
  net_wm_state_focused = XInternAtom(display, "_NET_WM_STATE_FOCUSED", False);
  net_wm_state_fullscreen = XInternAtom(display, "_NET_WM_STATE_FULLSCREEN", False);
  net_frame_extents = XInternAtom(display, "_NET_FRAME_EXTENTS", False);
  type_dialog = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DIALOG", False);
  type_utility = XInternAtom(display, "_NET_WM_WINDOW_TYPE_UTILITY", False);
  type_splash = XInternAtom(display, "_NET_WM_WINDOW_TYPE_SPLASH", False);
  type_dock = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DOCK", False);
  type_toolbar = XInternAtom(display, "_NET_WM_WINDOW_TYPE_TOOLBAR", False);
  type_menu = XInternAtom(display, "_NET_WM_WINDOW_TYPE_MENU", False);
  type_dropdown = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DROPDOWN_MENU", False);
  type_popup = XInternAtom(display, "_NET_WM_WINDOW_TYPE_POPUP_MENU", False);
  type_tooltip = XInternAtom(display, "_NET_WM_WINDOW_TYPE_TOOLTIP", False);
  type_notification = XInternAtom(display, "_NET_WM_WINDOW_TYPE_NOTIFICATION", False);
  type_combo = XInternAtom(display, "_NET_WM_WINDOW_TYPE_COMBO", False);
  type_dnd = XInternAtom(display, "_NET_WM_WINDOW_TYPE_DND", False);

  detectMonitors();
#ifdef HAVE_XRANDR
  int randr_error_base;
  if (XRRQueryExtension(display, &randr_event_base, &randr_error_base))
    XRRSelectInput(display, root, RRCrtcChangeNotifyMask |
                   RRScreenChangeNotifyMask | RROutputChangeNotifyMask);
#endif

  check_window = XCreateSimpleWindow(display, root, -1, -1, 1, 1, 0, 0, 0);
  const char name[] = "LainWM Modern";
  XChangeProperty(display, check_window, net_wm_name, utf8_string, 8,
                  PropModeReplace, (unsigned char *) name, sizeof(name) - 1);
  setWindowProperty(root, net_supporting_wm_check, check_window);
  setWindowProperty(check_window, net_supporting_wm_check, check_window);

  Atom supported[] = {
    net_supported, net_supporting_wm_check, net_client_list,
    net_client_list_stacking, net_number_of_desktops, net_desktop_geometry,
    net_desktop_viewport, net_current_desktop, net_workarea, net_active_window,
    net_close_window, net_wm_desktop, net_wm_state, net_wm_allowed_actions,
    net_wm_window_type, net_wm_state_max_vert, net_wm_state_max_horz,
    net_wm_state_shaded, net_wm_state_sticky, net_wm_state_hidden,
    net_wm_state_focused, net_wm_state_fullscreen, net_frame_extents
  };
  XChangeProperty(display, root, net_supported, XA_ATOM, 32, PropModeReplace,
                  (unsigned char *) supported, sizeof(supported) / sizeof(Atom));

  unsigned long geometry[2] = { width, height };
  unsigned long viewport[2] = { 0, 0 };
  std::vector<unsigned long> workarea(4 * desktop_count);
  for (unsigned int i = 0; i < desktop_count; ++i) {
    workarea[4 * i] = 0;
    workarea[4 * i + 1] = 0;
    workarea[4 * i + 2] = width;
    workarea[4 * i + 3] = height;
  }
  setCardinals(root, net_desktop_geometry, geometry, 2);
  setCardinals(root, net_desktop_viewport, viewport, 2);
  setCardinal(root, net_number_of_desktops, desktop_count);
  setCardinal(root, net_current_desktop, current_desktop);
  setCardinals(root, net_workarea, &workarea[0], 4 * desktop_count);
  setWindowList(net_client_list);
  setWindowList(net_client_list_stacking);
  XFlush(display);
}

void ModernEwmh::shutdown() {
  if (!display) return;
  if (check_window != None) XDestroyWindow(display, check_window);
  XDeleteProperty(display, root, net_supported);
  XDeleteProperty(display, root, net_supporting_wm_check);
  XDeleteProperty(display, root, net_client_list);
  XDeleteProperty(display, root, net_client_list_stacking);
  XDeleteProperty(display, root, net_active_window);
  XDeleteProperty(display, root, net_workarea);
  check_window = None;
  display = 0;
  randr_event_base = -1;
}

void ModernEwmh::addClient(Window w) {
  if (!display || w == None) return;
  for (std::vector<Window>::const_iterator i = clients.begin(); i != clients.end(); ++i)
    if (*i == w) return;
  clients.push_back(w);
  setWindowList(net_client_list);
  setWindowList(net_client_list_stacking);
  setCardinal(w, net_wm_desktop, current_desktop);
  Atom allowed[] = {
    XInternAtom(display, "_NET_WM_ACTION_MOVE", False),
    XInternAtom(display, "_NET_WM_ACTION_RESIZE", False),
    XInternAtom(display, "_NET_WM_ACTION_MINIMIZE", False),
    XInternAtom(display, "_NET_WM_ACTION_SHADE", False),
    XInternAtom(display, "_NET_WM_ACTION_STICK", False),
    XInternAtom(display, "_NET_WM_ACTION_MAXIMIZE_HORZ", False),
    XInternAtom(display, "_NET_WM_ACTION_MAXIMIZE_VERT", False),
    XInternAtom(display, "_NET_WM_ACTION_CLOSE", False)
  };
  setAtomList(w, net_wm_allowed_actions, allowed, sizeof(allowed) / sizeof(Atom));
  setAtomList(w, net_wm_window_type, &net_wm_window_type_normal, 1);
  setWindowState(w, false, false, false, false, false, false);
  XFlush(display);
}

void ModernEwmh::removeClient(Window w) {
  for (std::vector<Window>::iterator i = clients.begin(); i != clients.end(); ++i) {
    if (*i == w) { clients.erase(i); break; }
  }
  if (display) { setWindowList(net_client_list); setWindowList(net_client_list_stacking); }
}

void ModernEwmh::setActive(Window w) {
  if (display) setWindowProperty(root, net_active_window, w);
}

void ModernEwmh::setWindowState(Window w, bool max_vert, bool max_horz,
                                bool shaded, bool sticky, bool hidden,
                                bool focused, bool fullscreen) {
  if (!display || w == None) return;
  Atom list[8];
  int n = 0;
  if (fullscreen) list[n++] = net_wm_state_fullscreen;
  if (max_vert) list[n++] = net_wm_state_max_vert;
  if (max_horz) list[n++] = net_wm_state_max_horz;
  if (shaded)   list[n++] = net_wm_state_shaded;
  if (sticky)   list[n++] = net_wm_state_sticky;
  if (hidden)   list[n++] = net_wm_state_hidden;
  if (focused)  list[n++] = net_wm_state_focused;
  if (n == 0)
    XChangeProperty(display, w, net_wm_state, XA_ATOM, 32, PropModeReplace,
                    (unsigned char *) list, 0);
  else
    setAtomList(w, net_wm_state, list, n);
}

void ModernEwmh::setWindowDesktop(Window w, unsigned long desktop) {
  if (!display || w == None) return;
  if (desktop != AllDesktops && desktop >= desktop_count)
    desktop = desktop_count - 1;
  setCardinal(w, net_wm_desktop, desktop);
}

ModernEwmh::StateKind ModernEwmh::stateKind(Atom a) const {
  if (a == None) return StateNone;
  if (a == net_wm_state_max_vert) return StateMaxVert;
  if (a == net_wm_state_max_horz) return StateMaxHorz;
  if (a == net_wm_state_shaded)   return StateShaded;
  if (a == net_wm_state_sticky)   return StateSticky;
  if (a == net_wm_state_hidden)   return StateHidden;
  return StateNone;
}

void ModernEwmh::setDesktop(unsigned int d) {
  if (!display) return;
  current_desktop = d < desktop_count ? d : desktop_count - 1;
  setCardinal(root, net_current_desktop, current_desktop);
}

bool ModernEwmh::handleRandrEvent(XEvent *event) {
#ifndef HAVE_XRANDR
  (void) event;
  return false;
#else
  if (!display || randr_event_base < 0 ||
      (event->type != randr_event_base + RRScreenChangeNotify &&
       event->type != randr_event_base + RRNotify))
    return false;
  if (event->type == randr_event_base + RRScreenChangeNotify)
    XRRUpdateConfiguration(event);
  refreshMonitors();
  return true;
#endif
}

void ModernEwmh::refreshMonitors() {
  if (!display) return;
  detectMonitors();
  XWindowAttributes a;
  if (!XGetWindowAttributes(display, root, &a)) return;
  unsigned long geometry[2] = { (unsigned long) a.width, (unsigned long) a.height };
  setCardinals(root, net_desktop_geometry, geometry, 2);
  std::vector<unsigned long> workarea(4 * desktop_count);
  for (unsigned int i = 0; i < desktop_count; ++i) {
    workarea[4 * i] = 0;
    workarea[4 * i + 1] = 0;
    workarea[4 * i + 2] = a.width;
    workarea[4 * i + 3] = a.height;
  }
  setCardinals(root, net_workarea, &workarea[0], 4 * desktop_count);
  XFlush(display);
}

bool ModernEwmh::handles(Atom a) const {
  return a == net_close_window || a == net_current_desktop_msg;
}

void ModernEwmh::setFrameExtents(Window w, unsigned long l, unsigned long r,
                                 unsigned long t, unsigned long b) {
  if (!display || w == None || net_frame_extents == None) return;
  unsigned long v[4] = { l, r, t, b };
  setCardinals(w, net_frame_extents, v, 4);
}

static bool readAtoms(Display *d, Window w, Atom prop, std::vector<Atom> &out) {
  Atom type; int fmt; unsigned long n, after; unsigned char *data = 0;
  if (XGetWindowProperty(d, w, prop, 0, 32, False, XA_ATOM, &type, &fmt, &n,
                         &after, &data) != Success || !data) return false;
  if (type == XA_ATOM && fmt == 32)
    for (unsigned long i = 0; i < n; ++i) out.push_back(((Atom *) data)[i]);
  XFree(data);
  return !out.empty();
}

bool ModernEwmh::clientWantsFullscreen(Window w) {
  std::vector<Atom> v;
  if (!display || !readAtoms(display, w, net_wm_state, v)) return false;
  for (size_t i = 0; i < v.size(); ++i)
    if (v[i] == net_wm_state_fullscreen) return true;
  return false;
}

int ModernEwmh::windowTypeDecor(Window w) {
  std::vector<Atom> v;
  if (!display || !readAtoms(display, w, net_wm_window_type, v)) return 0;
  Atom t = v[0];
  if (t == type_splash || t == type_tooltip || t == type_notification ||
      t == type_dnd || t == type_dropdown || t == type_popup ||
      t == type_combo || t == type_menu || t == type_dock) return 1;
  if (t == type_utility || t == type_toolbar) return 2;
  return 0;
}
