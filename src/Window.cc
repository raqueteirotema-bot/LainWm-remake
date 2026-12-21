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

#ifndef   _GNU_SOURCE
#define   _GNU_SOURCE
#endif

#ifdef    HAVE_CONFIG_H
#  include "../config.h"
#endif

#include "i18n.hh"
#include "lainwm.hh"
#include "Icon.hh"
#include "Screen.hh"
#include "Split.hh"
#include "Toolbar.hh"
#include "Window.hh"
#include "Windowmenu.hh"
#include "Workspace.hh"

#ifdef    SLIT
#  include "Slit.hh"
#endif

#include <X11/Xatom.h>
#include <X11/keysym.h>

#ifdef    STDC_HEADERS
#  include <string.h>
#endif

#ifdef    DEBUG
#  ifdef    HAVE_STDIO_H
#    include <stdio.h>
#  endif
#endif

LainWMWindow::LainWMWindow(LainWM *b, Window w, BScreen *s) {
#ifdef    DEBUG
  fprintf(stderr,
	  i18n->
	  getMessage(
#  ifdef    NLS
		     WindowSet, WindowCreating,
#  else
		     0, 0,
#  endif
		     "LainWMWindow::LainWMWindow(): creating 0x%lx\n"),
	  w);
#endif

  lainwm = b;
  display = lainwm->getXDisplay();

  fullscreen = False; tiled = False;
  moving = resizing = shaded = maximized = visible = iconic = False;
  transient = focused = stuck = modal =  send_focus_message = managed = False;

  lainwm_attrib.workspace = workspace_number = window_number = -1;

  lainwm_attrib.flags = lainwm_attrib.attrib = lainwm_attrib.stack = 0l;
  lainwm_attrib.premax_x = lainwm_attrib.premax_y = 0;
  lainwm_attrib.premax_w = lainwm_attrib.premax_h = 0;

  client.window = w;

  frame.window = frame.plate = frame.title = frame.handle = None;
  frame.close_button = frame.iconify_button = frame.maximize_button = None;
  frame.right_grip = frame.left_grip = None;

  frame.utitle = frame.ftitle = frame.uhandle = frame.fhandle = None;
  frame.ulabel = frame.flabel = frame.ubutton = frame.fbutton = None;
  frame.pbutton = frame.ugrip = frame.fgrip = None;

  decorations.titlebar = decorations.border = decorations.handle = True;
  decorations.iconify = decorations.maximize = decorations.menu = True;
  functions.resize = functions.move = functions.iconify = functions.maximize = True;
  functions.close = decorations.close = False;

  client.wm_hint_flags = client.normal_hint_flags = 0;
  client.transient_for = client.transient = 0;
  client.title = 0;
  client.title_len = 0;
  client.icon_title = 0;
  client.mwm_hint = (MwmHints *) 0;
  client.lainwm_hint = (LainWMHints *) 0;

  windowmenu = 0;
  lastButtonPressTime = 0;
  timer = 0;
  screen = 0;
  image_ctrl = 0;

  lainwm->grab();
  if (! validateClient()) return;

  XWindowAttributes wattrib;
  if ((! XGetWindowAttributes(display, client.window, &wattrib)) ||
      (! wattrib.screen) || wattrib.override_redirect) {
#ifdef    DEBUG
    fprintf(stderr,
            i18n->
	    getMessage(
#  ifdef    NLS
		       WindowSet, WindowXGetWindowAttributesFail,
#  else
		       0, 0,
#  endif
		       "LainWMWindow::LainWMWindow(): XGetWindowAttributes "
		       "failed\n"));
#endif

    delete this;

    b->ungrab();
    return;
  }

  if (s)
    screen = s;
  else
    screen = lainwm->searchScreen(RootWindowOfScreen(wattrib.screen));

  if (! screen) {
#ifdef    DEBUG
    fprintf(stderr,
	    i18n->
	    getMessage(
#  ifdef    NLS
		       WindowSet, WindowCannotFindScreen,
#  else
		       0, 0,
#  endif
		       "LainWMWindow::LainWMWindow(): can't find screen\n"
		       "	for root window 0x%lx\n"),
	    RootWindowOfScreen(wattrib.screen));
#endif

    delete this;

    b->ungrab();
    return;
  }

  image_ctrl = screen->getImageControl();

  client.x = wattrib.x;
  client.y = wattrib.y;
  client.width = wattrib.width;
  client.height = wattrib.height;
  client.old_bw = wattrib.border_width;

  timer = new BTimer(lainwm, this);
  timer->setTimeout(lainwm->getAutoRaiseDelay());
  timer->fireOnce(True);

  getLainWMHints();
  if (! client.lainwm_hint)
    getMWMHints();

  getWMProtocols();
  getWMHints();
  getWMNormalHints();

#ifdef    SLIT
  if (client.initial_state == WithdrawnState) {
    screen->getSlit()->addClient(client.window);
    delete this;

    b->ungrab();
    return;
  }
#endif

  managed = True;
  lainwm->saveWindowSearch(client.window, this);
  screen->getEwmh()->addClient(client.window);

  Window win;
  if (XGetTransientForHint(display, client.window, &win)) {
    if (win && (win != client.window)) {
      LainWMWindow *tr;
      if ((tr = lainwm->searchWindow(win))) {
	while (tr->client.transient) tr = tr->client.transient;
	client.transient_for = tr;
	tr->client.transient = this;
	stuck = client.transient_for->stuck;
	transient = True;
      } else if (win == client.window_group) {
	if ((tr = lainwm->searchGroup(win, this))) {
	  while (tr->client.transient) tr = tr->client.transient;
	  client.transient_for = tr;
	  tr->client.transient = this;
	  stuck = client.transient_for->stuck;
	  transient = True;
	}
      }
    }

    if (win == screen->getRootWindow()) modal = True;
  }

  if (transient)
    decorations.maximize = decorations.handle =
      decorations.border = functions.maximize = False;
  {
    int wt = screen->getEwmh()->windowTypeDecor(client.window);
    if (wt == 1) {
      decorations.titlebar = decorations.handle = decorations.border =
        decorations.iconify = decorations.maximize = decorations.menu = False;
      functions.resize = functions.maximize = functions.iconify = False;
    } else if (wt == 2) {
      decorations.maximize = decorations.handle = decorations.border = False;
      functions.maximize = False;
    }
  }
  if ((client.normal_hint_flags & PMinSize) &&
      (client.normal_hint_flags & PMaxSize) &&
       client.max_width <= client.min_width &&
       client.max_height <= client.min_height)
    decorations.maximize = decorations.handle =
        functions.resize = functions.maximize = False;

  upsize();

  Bool place_window = True;
  if (lainwm->isStartup() || transient ||
      client.normal_hint_flags & (PPosition|USPosition)) {
    setGravityOffsets();

    if (frame.y < 0) frame.y = 0;
    if (frame.x < 0) frame.x = 0;

    if ((lainwm->isStartup()) ||
	(frame.x >= 0 &&
	 (signed) (frame.y + frame.y_border) >= 0 &&
	 frame.x <= (signed) screen->getWidth() &&
	 frame.y <= (signed) screen->getHeight()))
      place_window = False;
  }

  frame.window = createToplevelWindow(frame.x, frame.y, frame.width,
				      frame.height,
				      screen->getBorderWidth());
  lainwm->saveWindowSearch(frame.window, this);

  frame.plate = createChildWindow(frame.window);
  lainwm->saveWindowSearch(frame.plate, this);

  if (decorations.titlebar) {
    frame.title = createChildWindow(frame.window);
    frame.label = createChildWindow(frame.title);
    lainwm->saveWindowSearch(frame.title, this);
    lainwm->saveWindowSearch(frame.label, this);
  }

  if (decorations.handle) {
    frame.handle = createChildWindow(frame.window);
    lainwm->saveWindowSearch(frame.handle, this);

    frame.left_grip =
      createChildWindow(frame.handle, lainwm->getLowerLeftAngleCursor());
    lainwm->saveWindowSearch(frame.left_grip, this);

    frame.right_grip =
      createChildWindow(frame.handle, lainwm->getLowerRightAngleCursor());
    lainwm->saveWindowSearch(frame.right_grip, this);
  }

  associateClientWindow();

  if (! screen->isSloppyFocus())
    XGrabButton(display, Button1, 0, frame.plate, True, ButtonPressMask,
		GrabModeSync, GrabModeSync, None, None);

  XGrabButton(display, Button1, Mod1Mask, frame.window, True,
	      ButtonReleaseMask | ButtonMotionMask, GrabModeAsync,
	      GrabModeAsync, None, lainwm->getMoveCursor());
  XGrabButton(display, Button2, Mod1Mask, frame.window, True,
	      ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None, None);
  XGrabButton(display, Button3, Mod1Mask, frame.window, True,
	      ButtonReleaseMask | ButtonMotionMask, GrabModeAsync,
	      GrabModeAsync, None, lainwm->getLowerRightAngleCursor());

  positionWindows();
  XRaiseWindow(display, frame.plate);
  XMapSubwindows(display, frame.plate);
  if (decorations.titlebar) XMapSubwindows(display, frame.title);
  XMapSubwindows(display, frame.window);

  if (decorations.menu)
    windowmenu = new Windowmenu(this);

  decorate();

  if (workspace_number < 0 || workspace_number >= screen->getCount())
    screen->getCurrentWorkspace()->addWindow(this, place_window);
  else
    screen->getWorkspace(workspace_number)->addWindow(this, place_window);

  configure(frame.x, frame.y, frame.width, frame.height);

  if (shaded) {
    shaded = False;
    shade();
  }

  if (maximized && functions.maximize) {
    int m = maximized;
    maximized = False;

    maximize(m);
  }

  if (screen->getEwmh()->clientWantsFullscreen(client.window))
    setFullscreen(True);

  setFocusFlag(False);

  lainwm->ungrab();
}

LainWMWindow::~LainWMWindow(void) {
  if (screen->getSplit()) screen->getSplit()->forget(this);
  if (moving || resizing) {
    screen->hideGeometry();
    XUngrabPointer(display, CurrentTime);
  }

  if (workspace_number != -1 && window_number != -1)
    screen->getWorkspace(workspace_number)->removeWindow(this);
  else if (iconic)
    screen->removeIcon(this);

  if (timer) {
    if (timer->isTiming()) timer->stop();
    delete timer;
  }

  if (windowmenu) delete windowmenu;

  if (client.title)
    delete [] client.title;

  if (client.icon_title)
    delete [] client.icon_title;

  if (client.mwm_hint)
    XFree(client.mwm_hint);

  if (client.lainwm_hint)
    XFree(client.lainwm_hint);

  if (client.window_group)
    lainwm->removeGroupSearch(client.window_group);

  if (transient && client.transient_for)
    client.transient_for->client.transient = client.transient;
  if (client.transient)
    client.transient->client.transient_for = client.transient_for;

  if (frame.close_button) {
    lainwm->removeWindowSearch(frame.close_button);
    XDestroyWindow(display, frame.close_button);
  }

  if (frame.iconify_button) {
    lainwm->removeWindowSearch(frame.iconify_button);
    XDestroyWindow(display, frame.iconify_button);
  }

  if (frame.maximize_button) {
    lainwm->removeWindowSearch(frame.maximize_button);
    XDestroyWindow(display, frame.maximize_button);
  }

  if (frame.title) {
    if (frame.ftitle)
      image_ctrl->removeImage(frame.ftitle);

    if (frame.utitle)
      image_ctrl->removeImage(frame.utitle);

    if (frame.flabel)
      image_ctrl->removeImage(frame.flabel);

    if( frame.ulabel)
      image_ctrl->removeImage(frame.ulabel);

    lainwm->removeWindowSearch(frame.label);
    lainwm->removeWindowSearch(frame.title);
    XDestroyWindow(display, frame.label);
    XDestroyWindow(display, frame.title);
  }

  if (frame.handle) {
    if (frame.fhandle)
      image_ctrl->removeImage(frame.fhandle);

    if (frame.uhandle)
      image_ctrl->removeImage(frame.uhandle);

    if (frame.fgrip)
      image_ctrl->removeImage(frame.fgrip);

    if (frame.ugrip)
      image_ctrl->removeImage(frame.ugrip);

    lainwm->removeWindowSearch(frame.handle);
    lainwm->removeWindowSearch(frame.right_grip);
    lainwm->removeWindowSearch(frame.left_grip);
    XDestroyWindow(display, frame.right_grip);
    XDestroyWindow(display, frame.left_grip);
    XDestroyWindow(display, frame.handle);
  }

  if (frame.fbutton)
    image_ctrl->removeImage(frame.fbutton);

  if (frame.ubutton)
    image_ctrl->removeImage(frame.ubutton);

  if (frame.pbutton)
    image_ctrl->removeImage(frame.pbutton);

  if (frame.window) {
    lainwm->removeWindowSearch(frame.plate);
    XDestroyWindow(display, frame.plate);
  }

  if (frame.window) {
    lainwm->removeWindowSearch(frame.window);
    XDestroyWindow(display, frame.window);
  }

  if (managed) {
    screen->getEwmh()->removeClient(client.window);
    lainwm->removeWindowSearch(client.window);
    screen->removeNetizen(client.window);
  }
}

Window LainWMWindow::createToplevelWindow(int x, int y, unsigned int width,
					    unsigned int height,
					    unsigned int borderwidth)
{
  XSetWindowAttributes attrib_create;
  unsigned long create_mask = CWBackPixmap | CWBorderPixel | CWColormap |
                              CWOverrideRedirect | CWEventMask;

  attrib_create.background_pixmap = None;
  attrib_create.colormap = screen->getColormap();
  attrib_create.override_redirect = True;
  attrib_create.event_mask = ButtonPressMask | ButtonReleaseMask |
                             ButtonMotionMask | EnterWindowMask;

  return (XCreateWindow(display, screen->getRootWindow(), x, y, width, height,
			borderwidth, screen->getDepth(), InputOutput,
			screen->getVisual(), create_mask,
			&attrib_create));
}

Window LainWMWindow::createChildWindow(Window parent, Cursor cursor) {
  XSetWindowAttributes attrib_create;
  unsigned long create_mask = CWBackPixmap | CWBorderPixel |
                              CWEventMask;

  attrib_create.background_pixmap = None;
  attrib_create.event_mask = ButtonPressMask | ButtonReleaseMask |
                             ButtonMotionMask | ExposureMask |
                             EnterWindowMask | LeaveWindowMask;

  if (cursor) {
    create_mask |= CWCursor;
    attrib_create.cursor = cursor;
  }

  return (XCreateWindow(display, parent, 0, 0, 1, 1, 0,
			screen->getDepth(), InputOutput, screen->getVisual(),
			create_mask, &attrib_create));
}

void LainWMWindow::associateClientWindow(void) {
  XSetWindowBorderWidth(display, client.window, 0);
  getWMName();
  getWMIconName();

  XChangeSaveSet(display, client.window, SetModeInsert);
  XSetWindowAttributes attrib_set;

  XSelectInput(display, frame.plate, NoEventMask);
  XReparentWindow(display, client.window, frame.plate, 0, 0);
  XSelectInput(display, frame.plate, SubstructureRedirectMask);

  XFlush(display);

  attrib_set.event_mask = PropertyChangeMask | StructureNotifyMask |
                          FocusChangeMask;
  attrib_set.do_not_propagate_mask = ButtonPressMask | ButtonReleaseMask |
                                     ButtonMotionMask;

  XChangeWindowAttributes(display, client.window, CWEventMask|CWDontPropagate,
                          &attrib_set);

#ifdef    SHAPE
  if (lainwm->hasShapeExtensions()) {
    XShapeSelectInput(display, client.window, ShapeNotifyMask);

    int foo;
    unsigned int ufoo;

    XShapeQueryExtents(display, client.window, &frame.shaped, &foo, &foo,
		       &ufoo, &ufoo, &foo, &foo, &foo, &ufoo, &ufoo);

    if (frame.shaped) {
      XShapeCombineShape(display, frame.window, ShapeBounding,
			 frame.mwm_border_w, frame.y_border +
			 frame.mwm_border_w, client.window,
			 ShapeBounding, ShapeSet);

      int num = 1;
      XRectangle xrect[2];
      xrect[0].x = xrect[0].y = 0;
      xrect[0].width = frame.width;
      xrect[0].height = frame.y_border;

      if (decorations.handle) {
	xrect[1].x = 0;
	xrect[1].y = frame.y_handle;
	xrect[1].width = frame.width;
	xrect[1].height = frame.handle_h + screen->getBorderWidth();
	num++;
      }

      XShapeCombineRectangles(display, frame.window, ShapeBounding, 0, 0,
			      xrect, num, ShapeUnion, Unsorted);
    }
  }
#endif

  if (decorations.iconify) createIconifyButton();
  if (decorations.maximize) createMaximizeButton();
  if (decorations.close) createCloseButton();

  if (frame.ubutton) {
    if (frame.close_button)
      XSetWindowBackgroundPixmap(display, frame.close_button, frame.ubutton);
    if (frame.maximize_button)
      XSetWindowBackgroundPixmap(display, frame.maximize_button, frame.ubutton);
    if (frame.iconify_button)
      XSetWindowBackgroundPixmap(display, frame.iconify_button, frame.ubutton);
  } else {
    if (frame.close_button)
      XSetWindowBackground(display, frame.close_button, frame.ubutton_pixel);
    if (frame.maximize_button)
      XSetWindowBackground(display, frame.maximize_button, frame.ubutton_pixel);
    if (frame.iconify_button)
      XSetWindowBackground(display, frame.iconify_button, frame.ubutton_pixel);
  }
}

void LainWMWindow::decorate(void) {
  Pixmap tmp = frame.fbutton;
  BTexture *texture = &(screen->getWindowStyle()->b_focus);
  if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
    frame.fbutton = None;
    frame.fbutton_pixel = texture->getColor()->getPixel();
  } else
    frame.fbutton =
      image_ctrl->renderImage(frame.button_w, frame.button_h, texture);
  if (tmp) image_ctrl->removeImage(tmp);

  tmp = frame.ubutton;
  texture = &(screen->getWindowStyle()->b_unfocus);
  if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
    frame.ubutton = None;
    frame.ubutton_pixel = texture->getColor()->getPixel();
  } else
    frame.ubutton =
      image_ctrl->renderImage(frame.button_w, frame.button_h, texture);
  if (tmp) image_ctrl->removeImage(tmp);

  tmp = frame.pbutton;
  texture = &(screen->getWindowStyle()->b_pressed);
  if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
    frame.pbutton = None;
    frame.pbutton_pixel = texture->getColor()->getPixel();
  } else
    frame.pbutton =
      image_ctrl->renderImage(frame.button_w, frame.button_h, texture);
  if (tmp) image_ctrl->removeImage(tmp);

  if (decorations.titlebar) {
    tmp = frame.ftitle;
    texture = &(screen->getWindowStyle()->t_focus);
    if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
      frame.ftitle = None;
      frame.ftitle_pixel = texture->getColor()->getPixel();
    } else
      frame.ftitle =
        image_ctrl->renderImage(frame.width, frame.title_h, texture);
    if (tmp) image_ctrl->removeImage(tmp);

    tmp = frame.utitle;
    texture = &(screen->getWindowStyle()->t_unfocus);
    if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
      frame.utitle = None;
      frame.utitle_pixel = texture->getColor()->getPixel();
    } else
      frame.utitle =
        image_ctrl->renderImage(frame.width, frame.title_h, texture);
    if (tmp) image_ctrl->removeImage(tmp);

    XSetWindowBorder(display, frame.title,
                     screen->getBorderColor()->getPixel());

    decorateLabel();
  }

  if (decorations.border) {
    frame.fborder_pixel = screen->getWindowStyle()->f_focus.getPixel();
    frame.uborder_pixel = screen->getWindowStyle()->f_unfocus.getPixel();
  }

  if (decorations.handle) {
    tmp = frame.fhandle;
    texture = &(screen->getWindowStyle()->h_focus);
    if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
      frame.fhandle = None;
      frame.fhandle_pixel = texture->getColor()->getPixel();
    } else
      frame.fhandle =
        image_ctrl->renderImage(frame.width, frame.handle_h, texture);
    if (tmp) image_ctrl->removeImage(tmp);

    tmp = frame.uhandle;
    texture = &(screen->getWindowStyle()->h_unfocus);
    if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
      frame.uhandle = None;
      frame.uhandle_pixel = texture->getColor()->getPixel();
    } else
      frame.uhandle =
        image_ctrl->renderImage(frame.width, frame.handle_h, texture);
    if (tmp) image_ctrl->removeImage(tmp);

    tmp = frame.fgrip;
    texture = &(screen->getWindowStyle()->g_focus);
    if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
      frame.fgrip = None;
      frame.fgrip_pixel = texture->getColor()->getPixel();
    } else
      frame.fgrip =
        image_ctrl->renderImage(frame.grip_w, frame.grip_h, texture);
    if (tmp) image_ctrl->removeImage(tmp);

    tmp = frame.ugrip;
    texture = &(screen->getWindowStyle()->g_unfocus);
    if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
      frame.ugrip = None;
      frame.ugrip_pixel = texture->getColor()->getPixel();
    } else
      frame.ugrip =
        image_ctrl->renderImage(frame.grip_w, frame.grip_h, texture);
    if (tmp) image_ctrl->removeImage(tmp);

    XSetWindowBorder(display, frame.handle,
                     screen->getBorderColor()->getPixel());
    XSetWindowBorder(display, frame.left_grip,
                     screen->getBorderColor()->getPixel());
    XSetWindowBorder(display, frame.right_grip,
                     screen->getBorderColor()->getPixel());
  }

  XSetWindowBorder(display, frame.window,
                   screen->getBorderColor()->getPixel());
}

void LainWMWindow::decorateLabel(void) {
  Pixmap tmp = frame.flabel;
  BTexture *texture = &(screen->getWindowStyle()->l_focus);
  if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
    frame.flabel = None;
    frame.flabel_pixel = texture->getColor()->getPixel();
  } else
    frame.flabel =
      image_ctrl->renderImage(frame.label_w, frame.label_h, texture);
  if (tmp) image_ctrl->removeImage(tmp);

  tmp = frame.ulabel;
  texture = &(screen->getWindowStyle()->l_unfocus);
  if (texture->getTexture() == (BImage_Flat | BImage_Solid)) {
    frame.ulabel = None;
    frame.ulabel_pixel = texture->getColor()->getPixel();
  } else
    frame.ulabel =
      image_ctrl->renderImage(frame.label_w, frame.label_h, texture);
  if (tmp) image_ctrl->removeImage(tmp);
}

void LainWMWindow::createCloseButton(void) {
  if (decorations.close && frame.title != None) {
    frame.close_button = createChildWindow(frame.title);
    lainwm->saveWindowSearch(frame.close_button, this);
  }
}

void LainWMWindow::createIconifyButton(void) {
  if (decorations.iconify && frame.title != None) {
    frame.iconify_button = createChildWindow(frame.title);
    lainwm->saveWindowSearch(frame.iconify_button, this);
  }
}

void LainWMWindow::createMaximizeButton(void) {
  if (decorations.maximize && frame.title != None) {
    frame.maximize_button = createChildWindow(frame.title);
    lainwm->saveWindowSearch(frame.maximize_button, this);
  }
}

void LainWMWindow::positionButtons(Bool redecorate_label) {
  unsigned int bw = frame.button_w + frame.bevel_w + 1,
    by = frame.bevel_w + 1, lx = by, lw = frame.width - by;

  if (decorations.iconify && frame.iconify_button != None) {
    XMoveResizeWindow(display, frame.iconify_button, by, by,
		      frame.button_w, frame.button_h);
    XMapWindow(display, frame.iconify_button);
    XClearWindow(display, frame.iconify_button);

    lx += bw;
    lw -= bw;
  } else if (frame.iconify_button)
    XUnmapWindow(display, frame.iconify_button);

  int bx = frame.width - bw;

  if (decorations.close && frame.close_button != None) {
    XMoveResizeWindow(display, frame.close_button, bx, by,
		      frame.button_w, frame.button_h);
    XMapWindow(display, frame.close_button);
    XClearWindow(display, frame.close_button);

    bx -= bw;
    lw -= bw;
  } else if (frame.close_button)
    XUnmapWindow(display, frame.close_button);

  if (decorations.maximize && frame.maximize_button != None) {
    XMoveResizeWindow(display, frame.maximize_button, bx, by,
		      frame.button_w, frame.button_h);
    XMapWindow(display, frame.maximize_button);
    XClearWindow(display, frame.maximize_button);

    lw -= bw;
  } else if (frame.maximize_button)
    XUnmapWindow(display, frame.maximize_button);

  frame.label_w = lw - by;
  XMoveResizeWindow(display, frame.label, lx, frame.bevel_w,
                    frame.label_w, frame.label_h);
  if (redecorate_label) decorateLabel();

  redrawLabel();
  redrawAllButtons();
}

void LainWMWindow::reconfigure(void) {
  upsize();

  client.x = frame.x + frame.mwm_border_w + screen->getBorderWidth();
  client.y = frame.y + frame.y_border + frame.mwm_border_w +
	     screen->getBorderWidth();

  if (client.title) {
    if (i18n->multibyte()) {
      XRectangle ink, logical;
      XmbTextExtents(screen->getWindowStyle()->fontset,
		     client.title, client.title_len, &ink, &logical);
      client.title_text_w = logical.width;
    } else
      client.title_text_w = XTextWidth(screen->getWindowStyle()->font,
				       client.title, client.title_len);

    client.title_text_w += (frame.bevel_w * 4);
  }

  positionWindows();
  decorate();

  XClearWindow(display, frame.window);
  setFocusFlag(focused);

  configure(frame.x, frame.y, frame.width, frame.height);

  if (! screen->isSloppyFocus())
    XGrabButton(display, Button1, 0, frame.plate, True, ButtonPressMask,
		GrabModeSync, GrabModeSync, None, None);
  else
    XUngrabButton(display, Button1, 0, frame.plate);

  if (windowmenu) {
    windowmenu->move(windowmenu->getX(), frame.y + frame.title_h);
    windowmenu->reconfigure();
  }
}

void LainWMWindow::positionWindows(void) {
  XResizeWindow(display, frame.window, frame.width,
                ((shaded) ? frame.title_h : frame.height));
  XSetWindowBorderWidth(display, frame.window, screen->getBorderWidth());
  XSetWindowBorderWidth(display, frame.plate, screen->getFrameWidth() *
			decorations.border);
  XMoveResizeWindow(display, frame.plate, 0, frame.y_border,
                    client.width, client.height);
  XMoveResizeWindow(display, client.window, 0, 0, client.width, client.height);

  if (decorations.titlebar) {
    XSetWindowBorderWidth(display, frame.title, screen->getBorderWidth());
    XMoveResizeWindow(display, frame.title, -screen->getBorderWidth(),
		      -screen->getBorderWidth(), frame.width, frame.title_h);

    positionButtons();
  } else if (frame.title)
    XUnmapWindow(display, frame.title);

  if (decorations.handle) {
    XSetWindowBorderWidth(display, frame.handle, screen->getBorderWidth());
    XSetWindowBorderWidth(display, frame.left_grip, screen->getBorderWidth());
    XSetWindowBorderWidth(display, frame.right_grip, screen->getBorderWidth());

    XMoveResizeWindow(display, frame.handle, -screen->getBorderWidth(),
                      frame.y_handle - screen->getBorderWidth(),
		      frame.width, frame.handle_h);
    XMoveResizeWindow(display, frame.left_grip, -screen->getBorderWidth(),
		      -screen->getBorderWidth(), frame.grip_w, frame.grip_h);
    XMoveResizeWindow(display, frame.right_grip,
		      frame.width - frame.grip_w - screen->getBorderWidth(),
                      -screen->getBorderWidth(), frame.grip_w, frame.grip_h);
    XMapSubwindows(display, frame.handle);
  } else if (frame.handle)
    XUnmapWindow(display, frame.handle);
}

void LainWMWindow::getWMName(void) {
  if (client.title) {
    delete [] client.title;
    client.title = 0;
  }

  XTextProperty text_prop;
  char **list;
  int num;

  if (XGetWMName(display, client.window, &text_prop)) {
    if (text_prop.value && text_prop.nitems > 0) {
      if (text_prop.encoding != XA_STRING) {
	text_prop.nitems = strlen((char *) text_prop.value);

	if ((XmbTextPropertyToTextList(display, &text_prop,
				       &list, &num) == Success) &&
	    (num > 0) && *list) {
	  client.title = bstrdup(*list);
	  XFreeStringList(list);
	} else
	  client.title = bstrdup((char *) text_prop.value);
      } else
	client.title = bstrdup((char *) text_prop.value);

      XFree((char *) text_prop.value);
    } else
      client.title = bstrdup(i18n->getMessage(
#ifdef    NLS
					      WindowSet, WindowUnnamed,
#else
					      0, 0,
#endif
					      "Unnamed"));
  } else
    client.title = bstrdup(i18n->getMessage(
#ifdef    NLS
					    WindowSet, WindowUnnamed,
#else
					    0, 0,
#endif
					    "Unnamed"));

  client.title_len = strlen(client.title);

  if (i18n->multibyte()) {
    XRectangle ink, logical;
    XmbTextExtents(screen->getWindowStyle()->fontset,
		   client.title, client.title_len, &ink, &logical);
    client.title_text_w = logical.width;
  } else {
    client.title_len = strlen(client.title);
    client.title_text_w = XTextWidth(screen->getWindowStyle()->font,
				     client.title, client.title_len);
  }

  client.title_text_w += (frame.bevel_w * 4);
}

void LainWMWindow::getWMIconName(void) {
  if (client.icon_title) {
    delete [] client.icon_title;
    client.icon_title = (char *) 0;
  }

  XTextProperty text_prop;
  char **list;
  int num;

  if (XGetWMIconName(display, client.window, &text_prop)) {
    if (text_prop.value && text_prop.nitems > 0) {
      if (text_prop.encoding != XA_STRING) {
 	text_prop.nitems = strlen((char *) text_prop.value);

 	if ((XmbTextPropertyToTextList(display, &text_prop,
 				       &list, &num) == Success) &&
 	    (num > 0) && *list) {
 	  client.icon_title = bstrdup(*list);
 	  XFreeStringList(list);
 	} else
 	  client.icon_title = bstrdup((char *) text_prop.value);
      } else
 	client.icon_title = bstrdup((char *) text_prop.value);

      XFree((char *) text_prop.value);
    } else
      client.icon_title = bstrdup(client.title);
  } else
    client.icon_title = bstrdup(client.title);
}

void LainWMWindow::getWMProtocols(void) {
  Atom *proto;
  int num_return = 0;

  if (XGetWMProtocols(display, client.window, &proto, &num_return)) {
    for (int i = 0; i < num_return; ++i) {
      if (proto[i] == lainwm->getWMDeleteAtom())
	functions.close = decorations.close = True;
      else if (proto[i] == lainwm->getWMTakeFocusAtom())
        send_focus_message = True;
      else if (proto[i] == lainwm->getLainWMStructureMessagesAtom())
        screen->addNetizen(new Netizen(screen, client.window));
    }

    XFree(proto);
  }
}

void LainWMWindow::getWMHints(void) {
  XWMHints *wmhint = XGetWMHints(display, client.window);
  if (! wmhint) {
    visible = True;
    iconic = False;
    focus_mode = F_Passive;
    client.window_group = None;
    client.initial_state = NormalState;
  } else {
    client.wm_hint_flags = wmhint->flags;
    if (wmhint->flags & InputHint) {
      if (wmhint->input == True) {
	if (send_focus_message)
	  focus_mode = F_LocallyActive;
	else
	  focus_mode = F_Passive;
      } else {
	if (send_focus_message)
	  focus_mode = F_GloballyActive;
	else
	  focus_mode = F_NoInput;
      }
    } else
      focus_mode = F_Passive;

    if (wmhint->flags & StateHint)
      client.initial_state = wmhint->initial_state;
    else
      client.initial_state = NormalState;

    if (wmhint->flags & WindowGroupHint) {
      if (! client.window_group) {
	client.window_group = wmhint->window_group;
	lainwm->saveGroupSearch(client.window_group, this);
      }
    } else
      client.window_group = None;

    XFree(wmhint);
  }
}

void LainWMWindow::getWMNormalHints(void) {
  long icccm_mask;
  XSizeHints sizehint;
  if (! XGetWMNormalHints(display, client.window, &sizehint, &icccm_mask)) {
    client.min_width = client.min_height =
      client.base_width = client.base_height =
      client.width_inc = client.height_inc = 1;
    client.max_width = screen->getWidth();
    client.max_height = screen->getHeight();
    client.min_aspect_x = client.min_aspect_y =
      client.max_aspect_x = client.max_aspect_y = 1;
    client.win_gravity = NorthWestGravity;
  } else {
    client.normal_hint_flags = sizehint.flags;

    if (sizehint.flags & PMinSize) {
      client.min_width = sizehint.min_width;
      client.min_height = sizehint.min_height;
    } else
      client.min_width = client.min_height = 1;

    if (sizehint.flags & PMaxSize) {
      client.max_width = sizehint.max_width;
      client.max_height = sizehint.max_height;
    } else {
      client.max_width = screen->getWidth();
      client.max_height = screen->getHeight();
    }

    if (sizehint.flags & PResizeInc) {
      client.width_inc = sizehint.width_inc;
      client.height_inc = sizehint.height_inc;
    } else
      client.width_inc = client.height_inc = 1;

    if (sizehint.flags & PAspect) {
      client.min_aspect_x = sizehint.min_aspect.x;
      client.min_aspect_y = sizehint.min_aspect.y;
      client.max_aspect_x = sizehint.max_aspect.x;
      client.max_aspect_y = sizehint.max_aspect.y;
    } else
      client.min_aspect_x = client.min_aspect_y =
	client.max_aspect_x = client.max_aspect_y = 1;

    if (sizehint.flags & PBaseSize) {
      client.base_width = sizehint.base_width;
      client.base_height = sizehint.base_height;
    } else
      client.base_width = client.base_height = 0;

    if (sizehint.flags & PWinGravity)
      client.win_gravity = sizehint.win_gravity;
    else
      client.win_gravity = NorthWestGravity;
  }
}

void LainWMWindow::getMWMHints(void) {
  int format;
  Atom atom_return;
  unsigned long num, len;

  if (XGetWindowProperty(display, client.window,
                         lainwm->getMotifWMHintsAtom(), 0,
                         PropMwmHintsElements, False,
                         lainwm->getMotifWMHintsAtom(), &atom_return,
                         &format, &num, &len,
                         (unsigned char **) &client.mwm_hint) == Success &&
      client.mwm_hint)
    if (num == PropMwmHintsElements) {
      if (client.mwm_hint->flags & MwmHintsDecorations)
        if (client.mwm_hint->decorations & MwmDecorAll)
          decorations.titlebar = decorations.handle = decorations.border =
            decorations.iconify = decorations.maximize =
            decorations.close = decorations.menu = True;
        else {
          decorations.titlebar = decorations.handle = decorations.border =
            decorations.iconify = decorations.maximize =
            decorations.close = decorations.menu = False;

          if (client.mwm_hint->decorations & MwmDecorBorder)
            decorations.border = True;
          if (client.mwm_hint->decorations & MwmDecorHandle)
            decorations.handle = True;
          if (client.mwm_hint->decorations & MwmDecorTitle)
            decorations.titlebar = True;
          if (client.mwm_hint->decorations & MwmDecorMenu)
            decorations.menu = True;
          if (client.mwm_hint->decorations & MwmDecorIconify)
            decorations.iconify = True;
          if (client.mwm_hint->decorations & MwmDecorMaximize)
            decorations.maximize = True;
        }

      if (client.mwm_hint->flags & MwmHintsFunctions)
        if (client.mwm_hint->functions & MwmFuncAll)
          functions.resize = functions.move = functions.iconify =
            functions.maximize = functions.close = True;
        else {
          functions.resize = functions.move = functions.iconify =
            functions.maximize = functions.close = False;

          if (client.mwm_hint->functions & MwmFuncResize)
            functions.resize = True;
          if (client.mwm_hint->functions & MwmFuncMove)
            functions.move = True;
          if (client.mwm_hint->functions & MwmFuncIconify)
            functions.iconify = True;
          if (client.mwm_hint->functions & MwmFuncMaximize)
            functions.maximize = True;
          if (client.mwm_hint->functions & MwmFuncClose)
            functions.close = True;
        }
    }
}

void LainWMWindow::getLainWMHints(void) {
  int format;
  Atom atom_return;
  unsigned long num, len;

  if (XGetWindowProperty(display, client.window,
                         lainwm->getLainWMHintsAtom(), 0,
                         PropLainWMHintsElements, False,
                         lainwm->getLainWMHintsAtom(), &atom_return,
                         &format, &num, &len,
                         (unsigned char **) &client.lainwm_hint) == Success &&
      client.lainwm_hint)
    if (num == PropLainWMHintsElements) {
      if (client.lainwm_hint->flags & AttribShaded)
        shaded = (client.lainwm_hint->attrib & AttribShaded);

      if ((client.lainwm_hint->flags & AttribMaxHoriz) &&
          (client.lainwm_hint->flags & AttribMaxVert))
        maximized = ((client.lainwm_hint->attrib &
                      (AttribMaxHoriz | AttribMaxVert)) ?  1 : 0);
      else if (client.lainwm_hint->flags & AttribMaxVert)
        maximized = ((client.lainwm_hint->attrib & AttribMaxVert) ? 2 : 0);
      else if (client.lainwm_hint->flags & AttribMaxHoriz)
        maximized = ((client.lainwm_hint->attrib & AttribMaxHoriz) ? 3 : 0);

      if (client.lainwm_hint->flags & AttribOmnipresent)
        stuck = (client.lainwm_hint->attrib & AttribOmnipresent);

      if (client.lainwm_hint->flags & AttribWorkspace)
        workspace_number = client.lainwm_hint->workspace;

      if (client.lainwm_hint->flags & AttribDecoration) {
        switch (client.lainwm_hint->decoration) {
        case DecorNone:
          decorations.titlebar = decorations.border = decorations.handle =
            decorations.iconify = decorations.maximize =
            decorations.menu = False;
          functions.resize = functions.move = functions.iconify =
            functions.maximize = False;

          break;

        default:
        case DecorNormal:
          decorations.titlebar = decorations.border = decorations.handle =
            decorations.iconify = decorations.maximize =
            decorations.menu = True;
          functions.resize = functions.move = functions.iconify =
            functions.maximize = True;

          break;

        case DecorTiny:
          decorations.titlebar = decorations.iconify = decorations.menu =
            functions.move = functions.iconify = True;
          decorations.border = decorations.handle = decorations.maximize =
            functions.resize = functions.maximize = False;

          break;

        case DecorTool:
          decorations.titlebar = decorations.menu = functions.move = True;
          decorations.iconify = decorations.border = decorations.handle =
            decorations.maximize = functions.resize = functions.maximize =
            functions.iconify = False;

          break;
        }

        reconfigure();
      }
    }
}

void LainWMWindow::configure(int dx, int dy,
                               unsigned int dw, unsigned int dh) {
  Bool send_event = (frame.x != dx || frame.y != dy);

  if ((dw != frame.width) || (dh != frame.height)) {
    if ((((signed) frame.width) + dx) < 0) dx = 0;
    if ((((signed) frame.height) + dy) < 0) dy = 0;

    frame.x = dx;
    frame.y = dy;
    frame.width = dw;
    frame.height = dh;

    downsize();

#ifdef    SHAPE
    if (lainwm->hasShapeExtensions() && frame.shaped) {
      XShapeCombineShape(display, frame.window, ShapeBounding,
 		         frame.mwm_border_w, frame.y_border +
			 frame.mwm_border_w, client.window,
			 ShapeBounding, ShapeSet);

      int num = 1;
      XRectangle xrect[2];
      xrect[0].x = xrect[0].y = 0;
      xrect[0].width = frame.width;
      xrect[0].height = frame.y_border;

      if (decorations.handle) {
	xrect[1].x = 0;
	xrect[1].y = frame.y_handle;
	xrect[1].width = frame.width;
	xrect[1].height = frame.handle_h + screen->getBorderWidth();
	num++;
      }

      XShapeCombineRectangles(display, frame.window, ShapeBounding, 0, 0,
			      xrect, num, ShapeUnion, Unsorted);
    }
#endif

    XMoveResizeWindow(display, frame.window, frame.x, frame.y, frame.width,
                      frame.height);

    positionWindows();
    decorate();
    setFocusFlag(focused);
    redrawAllButtons();
    shaded = False;
  } else {
    frame.x = dx;
    frame.y = dy;

    XMoveWindow(display, frame.window, frame.x, frame.y);

    if (! moving) send_event = True;
  }

  if (send_event && ! moving) {
    client.x = dx + frame.mwm_border_w + screen->getBorderWidth();
    client.y = dy + frame.y_border + frame.mwm_border_w +
               screen->getBorderWidth();

    XEvent event;
    event.type = ConfigureNotify;

    event.xconfigure.display = display;
    event.xconfigure.event = client.window;
    event.xconfigure.window = client.window;
    event.xconfigure.x = client.x;
    event.xconfigure.y = client.y;
    event.xconfigure.width = client.width;
    event.xconfigure.height = client.height;
    event.xconfigure.border_width = client.old_bw;
    event.xconfigure.above = frame.window;
    event.xconfigure.override_redirect = False;

    XSendEvent(display, client.window, True, NoEventMask, &event);

    screen->updateNetizenConfigNotify(&event);
  }
}

Bool LainWMWindow::setInputFocus(void) {
  if (((signed) (frame.x + frame.width)) < 0) {
    if (((signed) (frame.y + frame.y_border)) < 0)
      configure(screen->getBorderWidth(), screen->getBorderWidth(),
                frame.width, frame.height);
    else if (frame.y > (signed) screen->getHeight())
      configure(screen->getBorderWidth(), screen->getHeight() - frame.height,
                frame.width, frame.height);
    else
      configure(screen->getBorderWidth(), frame.y + screen->getBorderWidth(),
                frame.width, frame.height);
  } else if (frame.x > (signed) screen->getWidth()) {
    if (((signed) (frame.y + frame.y_border)) < 0)
      configure(screen->getWidth() - frame.width, screen->getBorderWidth(),
                frame.width, frame.height);
    else if (frame.y > (signed) screen->getHeight())
      configure(screen->getWidth() - frame.width,
	        screen->getHeight() - frame.height, frame.width, frame.height);
    else
      configure(screen->getWidth() - frame.width,
                frame.y + screen->getBorderWidth(), frame.width, frame.height);
  }

  lainwm->grab();
  if (! validateClient()) return False;

  Bool ret = False;

  if (client.transient && modal)
    ret = client.transient->setInputFocus();
  else {
    if (! focused) {
      if (focus_mode == F_LocallyActive || focus_mode == F_Passive)
	XSetInputFocus(display, client.window,
                       RevertToPointerRoot, CurrentTime);
      else
        XSetInputFocus(display, screen->getRootWindow(),
                       RevertToNone, CurrentTime);

      lainwm->setFocusedWindow(this);

      if (send_focus_message) {
        XEvent ce;
        ce.xclient.type = ClientMessage;
        ce.xclient.message_type = lainwm->getWMProtocolsAtom();
        ce.xclient.display = display;
        ce.xclient.window = client.window;
        ce.xclient.format = 32;
        ce.xclient.data.l[0] = lainwm->getWMTakeFocusAtom();
        ce.xclient.data.l[1] = lainwm->getLastTime();
        ce.xclient.data.l[2] = 0l;
        ce.xclient.data.l[3] = 0l;
        ce.xclient.data.l[4] = 0l;
        XSendEvent(display, client.window, False, NoEventMask, &ce);
      }

      if (screen->isSloppyFocus() && screen->doAutoRaise()) timer->start();

      ret = True;
    }
  }

  lainwm->ungrab();

  return ret;
}

void LainWMWindow::iconify(void) {
  if (iconic) return;

  if (windowmenu) windowmenu->hide();

  setState(IconicState);

  XSelectInput(display, client.window, NoEventMask);
  XUnmapWindow(display, client.window);
  XSelectInput(display, client.window,
               PropertyChangeMask | StructureNotifyMask | FocusChangeMask);

  XUnmapWindow(display, frame.window);
  visible = False;
  iconic = True;

  screen->getWorkspace(workspace_number)->removeWindow(this);

  if (transient && client.transient_for) {
    if (! client.transient_for->iconic)
      client.transient_for->iconify();
  }
  screen->addIcon(this);

  if (client.transient)
    if (! client.transient->iconic)
      client.transient->iconify();

  updateEwmh();
}

void LainWMWindow::deiconify(Bool reassoc, Bool raise) {
  if (iconic || reassoc)
    screen->reassociateWindow(this, -1, False);
  else if (workspace_number != screen->getCurrentWorkspace()->getWorkspaceID())
    return;

  setState(NormalState);

  XSelectInput(display, client.window, NoEventMask);
  XMapWindow(display, client.window);
  XSelectInput(display, client.window,
               PropertyChangeMask | StructureNotifyMask | FocusChangeMask);

  XMapSubwindows(display, frame.window);
  XMapWindow(display, frame.window);

  if (iconic && screen->doFocusNew()) setInputFocus();

  visible = True;
  iconic = False;

  if (reassoc && client.transient) client.transient->deiconify(True, False);

  if (raise)
    screen->getWorkspace(workspace_number)->raiseWindow(this);

  updateEwmh();
}

void LainWMWindow::close(void) {
  XEvent ce;
  ce.xclient.type = ClientMessage;
  ce.xclient.message_type = lainwm->getWMProtocolsAtom();
  ce.xclient.display = display;
  ce.xclient.window = client.window;
  ce.xclient.format = 32;
  ce.xclient.data.l[0] = lainwm->getWMDeleteAtom();
  ce.xclient.data.l[1] = CurrentTime;
  ce.xclient.data.l[2] = 0l;
  ce.xclient.data.l[3] = 0l;
  ce.xclient.data.l[4] = 0l;
  XSendEvent(display, client.window, False, NoEventMask, &ce);
}

void LainWMWindow::withdraw(void) {
  visible = False;
  iconic = False;

  setState(WithdrawnState);
  XUnmapWindow(display, frame.window);

  XSelectInput(display, client.window, NoEventMask);
  XUnmapWindow(display, client.window);
  XSelectInput(display, client.window,
               PropertyChangeMask | StructureNotifyMask | FocusChangeMask);

  if (windowmenu) windowmenu->hide();
}

void LainWMWindow::maximize(unsigned int button) {
  if (tiled) return;
  if (! maximized) {
    int dx, dy;
    unsigned int dw, dh;
    int monitor_x, monitor_y;
    unsigned int monitor_width, monitor_height;

    screen->getMonitorGeometry(frame.x + (int) frame.width / 2,
                                frame.y + (int) frame.height / 2,
                                &monitor_x, &monitor_y,
                                &monitor_width, &monitor_height);

    lainwm_attrib.premax_x = frame.x;
    lainwm_attrib.premax_y = frame.y;
    lainwm_attrib.premax_w = frame.width;
    lainwm_attrib.premax_h = frame.height;

    dw = monitor_width;
    dw -= screen->getBorderWidth2x();
    dw -= frame.mwm_border_w * 2;
    dw -= client.base_width;

    dh = monitor_height;
    dh -= screen->getBorderWidth2x();
    dh -= frame.mwm_border_w * 2;
    dh -= ((frame.handle_h + screen->getBorderWidth()) * decorations.handle);
    dh -= client.base_height;
    dh -= frame.y_border;

    if (! screen->doFullMax())
      dh -= screen->getToolbar()->getExposedHeight() +
            screen->getBorderWidth();

    if (dw < client.min_width) dw = client.min_width;
    if (dh < client.min_height) dh = client.min_height;
    if (dw > client.max_width) dw = client.max_width;
    if (dh > client.max_height) dh = client.max_height;

    dw -= (dw % client.width_inc);
    dw += client.base_width;
    dh -= (dh % client.height_inc);
    dh += client.base_height;

    dw += frame.mwm_border_w * 2;

    dh += frame.y_border;
    dh += (frame.handle_h + screen->getBorderWidth());
    dh += frame.mwm_border_w * 2;

    dx = monitor_x + ((monitor_width - dw) / 2) - screen->getBorderWidth();

    if (screen->doFullMax()) {
      dy = monitor_y + ((monitor_height - dh) / 2) - screen->getBorderWidth();
    } else {
      dy = monitor_y + (((monitor_height - screen->getToolbar()->getExposedHeight())
		     - dh) / 2) - screen->getBorderWidth();

      switch (screen->getToolbarPlacement()) {
      case Toolbar::TopLeft:
      case Toolbar::TopCenter:
      case Toolbar::TopRight:
        dy += screen->getToolbar()->getExposedHeight() +
		      screen->getBorderWidth();
        break;
      }
    }

    if (button == 2) {
      dw = frame.width;
      dx = frame.x;
    } else if (button == 3) {
      dh = frame.height;
      dy = frame.y;
    }

    switch(button) {
    case 1:
      lainwm_attrib.flags |= AttribMaxHoriz | AttribMaxVert;
      lainwm_attrib.attrib |= AttribMaxHoriz | AttribMaxVert;

      break;

    case 2:
      lainwm_attrib.flags |= AttribMaxVert;
      lainwm_attrib.attrib |= AttribMaxVert;

      break;

    case 3:
      lainwm_attrib.flags |= AttribMaxHoriz;
      lainwm_attrib.attrib |= AttribMaxHoriz;

      break;
    }

    if (shaded) {
      lainwm_attrib.flags ^= AttribShaded;
      lainwm_attrib.attrib ^= AttribShaded;
      shaded = False;
    }

    maximized = True;

    configure(dx, dy, dw, dh);
    screen->getWorkspace(workspace_number)->raiseWindow(this);
    setState(current_state);
    updateEwmh();
  } else {
    maximized = False;

    lainwm_attrib.flags &= ! (AttribMaxHoriz | AttribMaxVert);
    lainwm_attrib.attrib &= ! (AttribMaxHoriz | AttribMaxVert);

    configure(lainwm_attrib.premax_x, lainwm_attrib.premax_y,
	      lainwm_attrib.premax_w, lainwm_attrib.premax_h);

    lainwm_attrib.premax_x = lainwm_attrib.premax_y = 0;
    lainwm_attrib.premax_w = lainwm_attrib.premax_h = 0;

    redrawAllButtons();
    setState(current_state);
    updateEwmh();
  }
}

void LainWMWindow::setFullscreen(Bool on) {
  if (on == fullscreen) return;
  if (on) {
    int mx, my; unsigned int mw, mh;
    screen->getMonitorGeometry(frame.x + (int) frame.width / 2,
                               frame.y + (int) frame.height / 2,
                               &mx, &my, &mw, &mh);
    fs_save.x = frame.x; fs_save.y = frame.y;
    fs_save.w = frame.width; fs_save.h = frame.height;
    fs_save.tb = decorations.titlebar; fs_save.hd = decorations.handle;
    fs_save.bd = decorations.border;   fs_save.ic = decorations.iconify;
    fs_save.mx = decorations.maximize; fs_save.cl = decorations.close;
    fs_save.mn = decorations.menu;
    fs_save.fr = functions.resize; fs_save.fm = functions.move;
    fs_save.fi = functions.iconify; fs_save.fx = functions.maximize;
    fs_save.fc = functions.close;
    decorations.titlebar = decorations.handle = decorations.border =
      decorations.iconify = decorations.maximize = decorations.menu = False;
    fullscreen = True;
    reconfigure();
    configure(mx, my, mw, mh);
    screen->getWorkspace(workspace_number)->raiseWindow(this);
  } else {
    fullscreen = False;
    decorations.titlebar = fs_save.tb; decorations.handle = fs_save.hd;
    decorations.border = fs_save.bd;   decorations.iconify = fs_save.ic;
    decorations.maximize = fs_save.mx; decorations.close = fs_save.cl;
    decorations.menu = fs_save.mn;
    functions.resize = fs_save.fr; functions.move = fs_save.fm;
    functions.iconify = fs_save.fi; functions.maximize = fs_save.fx;
    functions.close = fs_save.fc;
    reconfigure();
    configure(fs_save.x, fs_save.y, fs_save.w, fs_save.h);
    if (tiled) screen->getSplit()->settle(this);
  }
  setState(current_state);
  updateEwmh();
}

void LainWMWindow::setWorkspace(int n) {
  workspace_number = n;

  lainwm_attrib.flags |= AttribWorkspace;
  lainwm_attrib.workspace = workspace_number;

  updateEwmh();
}

void LainWMWindow::updateEwmh(void) {
  if (! screen || client.window == None) return;

  ModernEwmh *ewmh = screen->getEwmh();
  ewmh->setWindowState(client.window, maximized, maximized, shaded, stuck,
                       iconic, focused, fullscreen);
  {
    unsigned long b = (unsigned long) (frame.mwm_border_w + screen->getBorderWidth());
    unsigned long top = fullscreen ? 0 : b + (unsigned long) frame.y_border;
    unsigned long bot = fullscreen ? 0 : b + (unsigned long) (frame.handle_h * decorations.handle);
    ewmh->setFrameExtents(client.window, fullscreen ? 0 : b, fullscreen ? 0 : b, top, bot);
  }
  if (stuck)
    ewmh->setWindowDesktop(client.window, ModernEwmh::AllDesktops);
  else if (workspace_number >= 0)
    ewmh->setWindowDesktop(client.window, workspace_number);
  XFlush(display);
}

void LainWMWindow::shade(void) {
  if (decorations.titlebar)
    if (shaded) {
      XResizeWindow(display, frame.window, frame.width, frame.height);
      shaded = False;
      lainwm_attrib.flags ^= AttribShaded;
      lainwm_attrib.attrib ^= AttribShaded;

      setState(NormalState);
    } else {
      XResizeWindow(display, frame.window, frame.width, frame.title_h);
      shaded = True;
      lainwm_attrib.flags |= AttribShaded;
      lainwm_attrib.attrib |= AttribShaded;

      setState(IconicState);
    }
  updateEwmh();
}

void LainWMWindow::stick(void) {
  if (stuck) {
    lainwm_attrib.flags ^= AttribOmnipresent;
    lainwm_attrib.attrib ^= AttribOmnipresent;

    stuck = False;

    if (! iconic)
      screen->reassociateWindow(this, -1, True);

    setState(current_state);
  } else {
    stuck = True;

    lainwm_attrib.flags |= AttribOmnipresent;
    lainwm_attrib.attrib |= AttribOmnipresent;

    setState(current_state);
  }
  updateEwmh();
}

void LainWMWindow::setFocusFlag(Bool focus) {
  focused = focus;

  if (decorations.titlebar) {
    if (focused) {
      if (frame.ftitle)
        XSetWindowBackgroundPixmap(display, frame.title, frame.ftitle);
      else
        XSetWindowBackground(display, frame.title, frame.ftitle_pixel);
    } else {
      if (frame.utitle)
        XSetWindowBackgroundPixmap(display, frame.title, frame.utitle);
      else
        XSetWindowBackground(display, frame.title, frame.utitle_pixel);
    }
    XClearWindow(display, frame.title);

    redrawLabel();
    redrawAllButtons();
  }

  if (decorations.handle) {
    if (focused) {
      if (frame.fhandle)
        XSetWindowBackgroundPixmap(display, frame.handle, frame.fhandle);
      else
        XSetWindowBackground(display, frame.handle, frame.fhandle_pixel);

      if (frame.fgrip) {
        XSetWindowBackgroundPixmap(display, frame.right_grip, frame.fgrip);
        XSetWindowBackgroundPixmap(display, frame.left_grip, frame.fgrip);
      } else {
        XSetWindowBackground(display, frame.right_grip, frame.fgrip_pixel);
        XSetWindowBackground(display, frame.left_grip, frame.fgrip_pixel);
      }
    } else {
      if (frame.uhandle)
        XSetWindowBackgroundPixmap(display, frame.handle, frame.uhandle);
      else
        XSetWindowBackground(display, frame.handle, frame.uhandle_pixel);

      if (frame.ugrip) {
        XSetWindowBackgroundPixmap(display, frame.right_grip, frame.ugrip);
        XSetWindowBackgroundPixmap(display, frame.left_grip, frame.ugrip);
      } else {
        XSetWindowBackground(display, frame.right_grip, frame.ugrip_pixel);
        XSetWindowBackground(display, frame.left_grip, frame.ugrip_pixel);
      }
    }
    XClearWindow(display, frame.handle);
    XClearWindow(display, frame.right_grip);
    XClearWindow(display, frame.left_grip);
  }

  if (decorations.border) {
    if (focused)
      XSetWindowBorder(display, frame.plate, frame.fborder_pixel);
    else
      XSetWindowBorder(display, frame.plate, frame.uborder_pixel);
  }

  if (screen->isSloppyFocus() && screen->doAutoRaise()) timer->stop();

  updateEwmh();
}

void LainWMWindow::installColormap(Bool install) {
  lainwm->grab();
  if (! validateClient()) return;

  int i = 0, ncmap = 0;
  Colormap *cmaps = XListInstalledColormaps(display, client.window, &ncmap);
  XWindowAttributes wattrib;
  if (cmaps) {
    if (XGetWindowAttributes(display, client.window, &wattrib)) {
      if (install) {

	for (i = 0; i < ncmap; i++)
	  if (*(cmaps + i) == wattrib.colormap)

	    install = False;

	if (install)
	  XInstallColormap(display, wattrib.colormap);
      } else {

	for (i = 0; i < ncmap; i++)
	  if (*(cmaps + i) == wattrib.colormap)

	    XUninstallColormap(display, wattrib.colormap);
      }
    }

    XFree(cmaps);
  }

  lainwm->ungrab();
}

void LainWMWindow::setState(unsigned long new_state) {
  current_state = new_state;

  unsigned long state[2];
  state[0] = (unsigned long) current_state;
  state[1] = (unsigned long) None;
  XChangeProperty(display, client.window, lainwm->getWMStateAtom(),
		  lainwm->getWMStateAtom(), 32, PropModeReplace,
		  (unsigned char *) state, 2);

  XChangeProperty(display, client.window, lainwm->getLainWMAttributesAtom(),
                  lainwm->getLainWMAttributesAtom(), 32, PropModeReplace,
                  (unsigned char *) &lainwm_attrib, PropLainWMAttributesElements);
}

Bool LainWMWindow::getState(void) {
  current_state = 0;

  Atom atom_return;
  Bool ret = False;
  int foo;
  unsigned long *state, ulfoo, nitems;

  if ((XGetWindowProperty(display, client.window, lainwm->getWMStateAtom(),
			  0l, 2l, False, lainwm->getWMStateAtom(),
			  &atom_return, &foo, &nitems, &ulfoo,
			  (unsigned char **) &state) != Success) ||
      (! state)) {
    lainwm->ungrab();
    return False;
  }

  if (nitems >= 1) {
    current_state = (unsigned long) state[0];

    ret = True;
  }

  XFree((void *) state);

  return ret;
}

void LainWMWindow::setGravityOffsets(void) {

  switch (client.win_gravity) {

  case NorthWestGravity:
  case WestGravity:
  case SouthWestGravity:
  default:
    frame.x = client.x;
      break;

  case NorthEastGravity:
  case EastGravity:
  case SouthEastGravity:
    frame.x = (client.x + client.width) - frame.width;
    break;

  case StaticGravity:
  case ForgetGravity:
  case CenterGravity:
    frame.x = client.x - frame.mwm_border_w + screen->getBorderWidth();
  }

  switch (client.win_gravity) {

  case NorthWestGravity:
  case NorthGravity:
  case NorthEastGravity:
  default:
    frame.y = client.y;
    break;

  case SouthWestGravity:
  case SouthGravity:
  case SouthEastGravity:
    frame.y = (client.y + client.height) - frame.height;
    break;

  case StaticGravity:
  case ForgetGravity:
  case CenterGravity:
    frame.y = client.y - frame.y_border - frame.mwm_border_w -
      screen->getBorderWidth();
    break;
  }
}

void LainWMWindow::restoreAttributes(void) {
  if (! getState()) current_state = NormalState;

  Atom atom_return;
  int foo;
  unsigned long ulfoo, nitems;

  LainWMAttributes *net;
  if (XGetWindowProperty(display, client.window,
			 lainwm->getLainWMAttributesAtom(), 0l,
			 PropLainWMAttributesElements, False,
			 lainwm->getLainWMAttributesAtom(), &atom_return, &foo,
			 &nitems, &ulfoo, (unsigned char **) &net) ==
      Success && net && nitems == PropLainWMAttributesElements) {
    lainwm_attrib.flags = net->flags;
    lainwm_attrib.attrib = net->attrib;
    lainwm_attrib.workspace = net->workspace;
    lainwm_attrib.stack = net->stack;
    lainwm_attrib.premax_x = net->premax_x;
    lainwm_attrib.premax_y = net->premax_y;
    lainwm_attrib.premax_w = net->premax_w;
    lainwm_attrib.premax_h = net->premax_h;

    XFree((void *) net);
  } else
    return;

  if (lainwm_attrib.flags & AttribShaded &&
      lainwm_attrib.attrib & AttribShaded) {
    int save_state =
      ((current_state == IconicState) ? NormalState : current_state);

    shaded = False;
    shade();

    current_state = save_state;
  }

  if (((int) lainwm_attrib.workspace != screen->getCurrentWorkspaceID()) &&
      ((int) lainwm_attrib.workspace < screen->getCount())) {
    screen->reassociateWindow(this, lainwm_attrib.workspace, True);

    if (current_state == NormalState) current_state = WithdrawnState;
  } else if (current_state == WithdrawnState)
    current_state = NormalState;

  if (lainwm_attrib.flags & AttribOmnipresent &&
      lainwm_attrib.attrib & AttribOmnipresent) {
    stuck = False;
    stick();

    current_state = NormalState;
  }

  if ((lainwm_attrib.flags & AttribMaxHoriz) ||
      (lainwm_attrib.flags & AttribMaxVert)) {
    int x = lainwm_attrib.premax_x, y = lainwm_attrib.premax_y;
    unsigned int w = lainwm_attrib.premax_w, h = lainwm_attrib.premax_h;
    maximized = False;

    int m;
    if ((lainwm_attrib.flags & AttribMaxHoriz) &&
        (lainwm_attrib.flags & AttribMaxVert))
      m = ((lainwm_attrib.attrib & (AttribMaxHoriz | AttribMaxVert)) ?
           1 : 0);
    else if (lainwm_attrib.flags & AttribMaxVert)
      m = ((lainwm_attrib.attrib & AttribMaxVert) ? 2 : 0);
    else if (lainwm_attrib.flags & AttribMaxHoriz)
      m = ((lainwm_attrib.attrib & AttribMaxHoriz) ? 3 : 0);
    else
      m = 0;

    if (m) maximize(m);

    lainwm_attrib.premax_x = x;
    lainwm_attrib.premax_y = y;
    lainwm_attrib.premax_w = w;
    lainwm_attrib.premax_h = h;
  }

  setState(current_state);
}

void LainWMWindow::restoreGravity(void) {

  switch (client.win_gravity) {

  case NorthWestGravity:
  case WestGravity:
  case SouthWestGravity:
  default:
    client.x = frame.x;
    break;

  case NorthEastGravity:
  case EastGravity:
  case SouthEastGravity:
    client.x = (frame.x + frame.width) - client.width;
    break;
  }

  switch (client.win_gravity) {

  case NorthWestGravity:
  case NorthGravity:
  case NorthEastGravity:
  default:
    client.y = frame.y;
    break;

  case SouthWestGravity:
  case SouthGravity:
  case SouthEastGravity:
    client.y = (frame.y + frame.height) - client.height;
    break;
  }
}

void LainWMWindow::redrawLabel(void) {
  int dx = (frame.bevel_w * 2), dlen = client.title_len;
  unsigned int l = client.title_text_w;

  if (focused) {
    if (frame.flabel)
      XSetWindowBackgroundPixmap(display, frame.label, frame.flabel);
    else
      XSetWindowBackground(display, frame.label, frame.flabel_pixel);
  } else {
    if (frame.ulabel)
      XSetWindowBackgroundPixmap(display, frame.label, frame.ulabel);
    else
      XSetWindowBackground(display, frame.label, frame.ulabel_pixel);
  }
  XClearWindow(display, frame.label);

  if (client.title_text_w > frame.label_w)
    for (; dlen >= 0; dlen--) {
      if (i18n->multibyte()) {
	XRectangle ink, logical;
	XmbTextExtents(screen->getWindowStyle()->fontset, client.title, dlen,
		       &ink, &logical);
	l = logical.width;
      } else
	l = XTextWidth(screen->getWindowStyle()->font, client.title, dlen);

      l += (frame.bevel_w * 4);

      if (l < frame.label_w)
	break;
    }

  switch (screen->getWindowStyle()->justify) {
  case BScreen::RightJustify:
    dx += frame.label_w - l;
    break;

  case BScreen::CenterJustify:
    dx += (frame.label_w - l) / 2;
    break;
  }

  if (i18n->multibyte())
    XmbDrawString(display, frame.label,
		  screen->getWindowStyle()->fontset,
		  ((focused) ? screen->getWindowStyle()->l_text_focus_gc :
		   screen->getWindowStyle()->l_text_unfocus_gc), dx, 1 -
		  screen->getWindowStyle()->fontset_extents->max_ink_extent.y,
		  client.title, dlen);
  else
    XDrawString(display, frame.label,
		((focused) ? screen->getWindowStyle()->l_text_focus_gc :
		 screen->getWindowStyle()->l_text_unfocus_gc), dx,
		screen->getWindowStyle()->font->ascent + 1, client.title,
		dlen);
}

void LainWMWindow::redrawAllButtons(void) {
  if (frame.iconify_button) redrawIconifyButton(False);
  if (frame.maximize_button) redrawMaximizeButton(maximized);
  if (frame.close_button) redrawCloseButton(False);
}

void LainWMWindow::redrawIconifyButton(Bool pressed) {
  if (! pressed) {
    if (focused) {
      if (frame.fbutton)
        XSetWindowBackgroundPixmap(display, frame.iconify_button, frame.fbutton);
      else
        XSetWindowBackground(display, frame.iconify_button, frame.fbutton_pixel);
    } else {
      if (frame.ubutton)
        XSetWindowBackgroundPixmap(display, frame.iconify_button, frame.ubutton);
      else
        XSetWindowBackground(display, frame.iconify_button, frame.ubutton_pixel);
    }
  } else {
    if (frame.pbutton)
      XSetWindowBackgroundPixmap(display, frame.iconify_button, frame.pbutton);
    else
      XSetWindowBackground(display, frame.iconify_button, frame.pbutton_pixel);
  }
  XClearWindow(display, frame.iconify_button);

  XDrawRectangle(display, frame.iconify_button,
		 ((focused) ? screen->getWindowStyle()->b_pic_focus_gc :
		  screen->getWindowStyle()->b_pic_unfocus_gc),
		 2, frame.button_h - 5, frame.button_w - 5, 2);
}

void LainWMWindow::redrawMaximizeButton(Bool pressed) {
  if (! pressed) {
    if (focused) {
      if (frame.fbutton)
        XSetWindowBackgroundPixmap(display, frame.maximize_button, frame.fbutton);
      else
        XSetWindowBackground(display, frame.maximize_button, frame.fbutton_pixel);
    } else {
      if (frame.ubutton)
        XSetWindowBackgroundPixmap(display, frame.maximize_button, frame.ubutton);
      else
        XSetWindowBackground(display, frame.maximize_button, frame.ubutton_pixel);
    }
  } else {
    if (frame.pbutton)
      XSetWindowBackgroundPixmap(display, frame.maximize_button, frame.pbutton);
    else
      XSetWindowBackground(display, frame.maximize_button, frame.pbutton_pixel);
  }
  XClearWindow(display, frame.maximize_button);

  XDrawRectangle(display, frame.maximize_button,
		 ((focused) ? screen->getWindowStyle()->b_pic_focus_gc :
		  screen->getWindowStyle()->b_pic_unfocus_gc),
		 2, 2, frame.button_w - 5, frame.button_h - 5);
  XDrawLine(display, frame.maximize_button,
	    ((focused) ? screen->getWindowStyle()->b_pic_focus_gc :
	     screen->getWindowStyle()->b_pic_unfocus_gc),
	    2, 3, frame.button_w - 3, 3);
}

void LainWMWindow::redrawCloseButton(Bool pressed) {
  if (! pressed) {
    if (focused) {
      if (frame.fbutton)
        XSetWindowBackgroundPixmap(display, frame.close_button, frame.fbutton);
      else
        XSetWindowBackground(display, frame.close_button, frame.fbutton_pixel);
    } else {
      if (frame.ubutton)
        XSetWindowBackgroundPixmap(display, frame.close_button, frame.ubutton);
      else
        XSetWindowBackground(display, frame.close_button, frame.ubutton_pixel);
    }
  } else {
    if (frame.pbutton)
      XSetWindowBackgroundPixmap(display, frame.close_button, frame.pbutton);
    else
      XSetWindowBackground(display, frame.close_button, frame.pbutton_pixel);
  }
  XClearWindow(display, frame.close_button);

  XDrawLine(display, frame.close_button,
	    ((focused) ? screen->getWindowStyle()->b_pic_focus_gc :
	     screen->getWindowStyle()->b_pic_unfocus_gc), 2, 2,
            frame.button_w - 3, frame.button_h - 3);
  XDrawLine(display, frame.close_button,
	    ((focused) ? screen->getWindowStyle()->b_pic_focus_gc :
	     screen->getWindowStyle()->b_pic_unfocus_gc), 2,
	    frame.button_h - 3,
            frame.button_w - 3, 2);
}

void LainWMWindow::mapRequestEvent(XMapRequestEvent *re) {
  if (re->window == client.window) {
#ifdef    DEBUG
    fprintf(stderr,
	    i18n->getMessage(
#ifdef    NLS
			     WindowSet, WindowMapRequest,
#else
			     0, 0,
#endif
			     "LainWMWindow::mapRequestEvent() for 0x%lx\n"),
            client.window);
#endif

    lainwm->grab();
    if (! validateClient()) return;

    Bool get_state_ret = getState();
    if (! (get_state_ret && lainwm->isStartup())) {
      if ((client.wm_hint_flags & StateHint) &&
          (! (current_state == NormalState || current_state == IconicState)))
        current_state = client.initial_state;
      else
        current_state = NormalState;
    } else if (iconic)
      current_state = NormalState;

    switch (current_state) {
    case IconicState:
      iconify();

      break;

    case WithdrawnState:
      withdraw();

      break;

    case NormalState:
    case InactiveState:
    case ZoomState:
    default:
      deiconify(False);

      break;
    }

    lainwm->ungrab();
  }
}

void LainWMWindow::mapNotifyEvent(XMapEvent *ne) {
  if ((ne->window == client.window) && (! ne->override_redirect) && (visible)) {
    lainwm->grab();
    if (! validateClient()) return;

    if (decorations.titlebar) positionButtons();

    setState(NormalState);

    redrawAllButtons();

    if (transient || screen->doFocusNew())
      setInputFocus();
    else
      setFocusFlag(False);

    visible = True;
    iconic = False;

    lainwm->ungrab();
  }
}

void LainWMWindow::unmapNotifyEvent(XUnmapEvent *ue) {
  if (ue->window == client.window) {
#ifdef    DEBUG
    fprintf(stderr,
	    i18n->getMessage(
#ifdef    NLS
			     WindowSet, WindowUnmapNotify,
#else
			     0, 0,
#endif
			     "LainWMWindow::unmapNotifyEvent() for 0x%lx\n"),
            client.window);
#endif

    lainwm->grab();
    if (! validateClient()) return;

    XChangeSaveSet(display, client.window, SetModeDelete);
    XSelectInput(display, client.window, NoEventMask);

    XDeleteProperty(display, client.window, lainwm->getWMStateAtom());
    XDeleteProperty(display, client.window, lainwm->getLainWMAttributesAtom());

    XUnmapWindow(display, frame.window);
    XUnmapWindow(display, client.window);

    XEvent dummy;
    if (! XCheckTypedWindowEvent(display, client.window, ReparentNotify,
				 &dummy)) {
#ifdef    DEBUG
      fprintf(stderr,
	      i18n->getMessage(
#ifdef    NLS
			       WindowSet, WindowUnmapNotifyReparent,
#else
			       0, 0,
#endif
			       "LainWMWindow::unmapNotifyEvent(): reparent 0x%lx to "
			       "root.\n"), client.window);
#endif

      restoreGravity();
      XReparentWindow(display, client.window, screen->getRootWindow(),
		      client.x, client.y);
    }

    XFlush(display);

    lainwm->ungrab();

    delete this;
  }
}

void LainWMWindow::destroyNotifyEvent(XDestroyWindowEvent *de) {
  if (de->window == client.window) {
    XUnmapWindow(display, frame.window);

    delete this;
  }
}

void LainWMWindow::propertyNotifyEvent(Atom atom) {
  lainwm->grab();
  if (! validateClient()) return;

  switch(atom) {
  case XA_WM_CLASS:
  case XA_WM_CLIENT_MACHINE:
  case XA_WM_COMMAND:
    break;

  case XA_WM_TRANSIENT_FOR:

    Window win;
    if (XGetTransientForHint(display, client.window, &win)) {
      if (win && (win != client.window))
        if ((client.transient_for = lainwm->searchWindow(win))) {
          client.transient_for->client.transient = this;
          stuck = client.transient_for->stuck;
          transient = True;
        } else if (win == client.window_group) {

          if ((client.transient_for = lainwm->searchGroup(win, this))) {
            client.transient_for->client.transient = this;
            stuck = client.transient_for->stuck;
            transient = True;
          }
        }

      if (win == screen->getRootWindow()) modal = True;
    }

    if (transient)
      decorations.maximize = decorations.handle =
        decorations.border = functions.maximize = False;

    reconfigure();

    break;

  case XA_WM_HINTS:
    getWMHints();
    break;

  case XA_WM_ICON_NAME:
    getWMIconName();
    if (iconic) screen->iconUpdate();
    break;

  case XA_WM_NAME:
    getWMName();

    if (decorations.titlebar)
      redrawLabel();

    if (! iconic)
      screen->getWorkspace(workspace_number)->update();

    break;

  case XA_WM_NORMAL_HINTS: {
    getWMNormalHints();

    if ((client.normal_hint_flags & PMinSize) &&
        (client.normal_hint_flags & PMaxSize)) {
      if (client.max_width <= client.min_width &&
          client.max_height <= client.min_height)
        decorations.maximize = decorations.handle =
	    functions.resize = functions.maximize = False;
      else
        decorations.maximize = decorations.handle =
	    functions.resize = functions.maximize = True;
    }

    int x = frame.x, y = frame.y;
    unsigned int w = frame.width, h = frame.height;

    upsize();

    if ((x != frame.x) || (y != frame.y) ||
        (w != frame.width) || (h != frame.height))
      reconfigure();

    break; }

  default:
    if (atom == lainwm->getWMProtocolsAtom()) {
      getWMProtocols();

      if (decorations.close && (! frame.close_button)) {
        createCloseButton();
        if (decorations.titlebar) positionButtons(True);
        if (windowmenu) windowmenu->reconfigure();
      }
    }

    break;
  }

  lainwm->ungrab();
}

void LainWMWindow::exposeEvent(XExposeEvent *ee) {
  if (frame.label == ee->window && decorations.titlebar)
    redrawLabel();
  else if (frame.close_button == ee->window)
    redrawCloseButton(False);
  else if (frame.maximize_button == ee->window)
    redrawMaximizeButton(maximized);
  else if (frame.iconify_button == ee->window)
    redrawIconifyButton(False);
}

void LainWMWindow::configureRequestEvent(XConfigureRequestEvent *cr) {
  if (cr->window == client.window) {
    lainwm->grab();
    if (! validateClient()) return;

    int cx = frame.x, cy = frame.y;
    unsigned int cw = frame.width, ch = frame.height;

    if (cr->value_mask & CWBorderWidth)
      client.old_bw = cr->border_width;

    if (cr->value_mask & CWX)
      cx = cr->x - frame.mwm_border_w - screen->getBorderWidth();

    if (cr->value_mask & CWY)
      cy = cr->y - frame.y_border - frame.mwm_border_w -
        screen->getBorderWidth();

    if (cr->value_mask & CWWidth)
      cw = cr->width + (frame.mwm_border_w * 2);

    if (cr->value_mask & CWHeight)
      ch = cr->height + frame.y_border + (frame.mwm_border_w * 2) +
        (screen->getBorderWidth() * decorations.handle) + frame.handle_h;

    if (! fullscreen && ! maximized) {
      if ((cr->value_mask & CWY) && cy < 0) cy = 0;
      if ((cr->value_mask & CWX) && cx < 0) cx = 0;
    }

    if (fullscreen || tiled) {

    } else if (frame.x != cx || frame.y != cy ||
        frame.width != cw || frame.height != ch)
      configure(cx, cy, cw, ch);

    if (cr->value_mask & CWStackMode) {
      switch (cr->detail) {
      case Above:
      case TopIf:
      default:
	if (iconic) deiconify();
	screen->getWorkspace(workspace_number)->raiseWindow(this);
	break;

      case Below:
      case BottomIf:
	if (iconic) deiconify();
	screen->getWorkspace(workspace_number)->lowerWindow(this);
	break;
      }
    }

    lainwm->ungrab();
  }
}

void LainWMWindow::buttonPressEvent(XButtonEvent *be) {
  lainwm->grab();
  if (! validateClient()) return;

  if (frame.maximize_button == be->window) {
    redrawMaximizeButton(True);
  } else if (be->button == 1 || (be->button == 3 && be->state == Mod1Mask)) {
    if ((! focused) && (! screen->isSloppyFocus()))
      setInputFocus();

    if (frame.iconify_button == be->window) {
      redrawIconifyButton(True);
    } else if (frame.close_button == be->window) {
      redrawCloseButton(True);
    } else if (frame.plate == be->window) {
      if ((! focused) && (! screen->isSloppyFocus()))
	setInputFocus();

      if (windowmenu && windowmenu->isVisible()) windowmenu->hide();

      screen->getWorkspace(workspace_number)->raiseWindow(this);

      XAllowEvents(display, ReplayPointer, be->time);
    } else {
      if (frame.title == be->window || frame.label == be->window) {
	if (((be->time - lastButtonPressTime) <=
	     lainwm->getDoubleClickInterval()) ||
            (be->state & ControlMask)) {
	  lastButtonPressTime = 0;
	  shade();
	} else
	  lastButtonPressTime = be->time;
      }

      frame.grab_x = be->x_root - frame.x - screen->getBorderWidth();
      frame.grab_y = be->y_root - frame.y - screen->getBorderWidth();

      if (windowmenu && windowmenu->isVisible()) windowmenu->hide();

      screen->getWorkspace(workspace_number)->raiseWindow(this);
    }
  } else if (be->button == 2 && (be->window != frame.iconify_button) &&
	                        (be->window != frame.close_button)) {
    screen->getWorkspace(workspace_number)->lowerWindow(this);
  } else if (windowmenu && be->button == 3 &&
	     (frame.title == be->window || frame.label == be->window ||
	      frame.handle == be->window || frame.window == be->window)) {
    int mx = 0, my = 0;

    if (frame.title == be->window || frame.label == be->window) {
      mx = be->x_root - (windowmenu->getWidth() / 2);
      my = frame.y + frame.title_h;
    } else if (frame.handle == be->window) {
      mx = be->x_root - (windowmenu->getWidth() / 2);
      my = frame.y + frame.y_handle - windowmenu->getHeight();
    } else {
      mx = be->x_root - (windowmenu->getWidth() / 2);

      if (be->y <= (signed) frame.bevel_w)
	my = frame.y + frame.y_border;
      else
	my = be->y_root - (windowmenu->getHeight() / 2);
    }

    if (mx > (signed) (frame.x + frame.width - windowmenu->getWidth()))
      mx = frame.x + frame.width - windowmenu->getWidth();
    if (mx < frame.x)
      mx = frame.x;

    if (my > (signed) (frame.y + frame.y_handle - windowmenu->getHeight()))
      my = frame.y + frame.y_handle - windowmenu->getHeight();
    if (my < (signed) (frame.y + ((decorations.titlebar) ? frame.title_h :
			     	  frame.y_border)))
      my = frame.y +
	((decorations.titlebar) ? frame.title_h : frame.y_border);

    if (windowmenu)
      if (! windowmenu->isVisible()) {
	windowmenu->move(mx, my);
	windowmenu->show();
        XRaiseWindow(display, windowmenu->getWindowID());
        XRaiseWindow(display, windowmenu->getSendToMenu()->getWindowID());
      } else
	windowmenu->hide();
  }

  lainwm->ungrab();
}

void LainWMWindow::buttonReleaseEvent(XButtonEvent *re) {
  lainwm->grab();
  if (! validateClient()) return;

  if (re->window == frame.maximize_button) {
    if ((re->x >= 0) && ((unsigned) re->x <= frame.button_w) &&
        (re->y >= 0) && ((unsigned) re->y <= frame.button_h)) {
      maximize(re->button);
    } else
      redrawMaximizeButton(maximized);
  } else if (moving) {
    moving = False;

    lainwm->maskWindowEvents(0, (LainWMWindow *) 0);

    if (! screen->doOpaqueMove()) {
      XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		     frame.move_x, frame.move_y, frame.resize_w,
		     frame.resize_h);

      configure(frame.move_x, frame.move_y, frame.width, frame.height);
      lainwm->ungrab();
    } else
      configure(frame.x, frame.y, frame.width, frame.height);

    screen->hideGeometry();
    XUngrabPointer(display, CurrentTime);
    if (tiled) screen->getSplit()->settle(this);
  } else if (resizing) {
    XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		   frame.resize_x, frame.resize_y,
		   frame.resize_w, frame.resize_h);

    screen->hideGeometry();

    if (re->window == frame.left_grip)
      left_fixsize();
    else
      right_fixsize();

    resizing = False;
    configure(frame.resize_x, frame.resize_y,
	      frame.resize_w - screen->getBorderWidth2x(),
	      frame.resize_h - screen->getBorderWidth2x());

    lainwm->ungrab();
    XUngrabPointer(display, CurrentTime);
  } else if (re->window == frame.window) {
    if (re->button == 2 && re->state == Mod1Mask)
      XUngrabPointer(display, CurrentTime);
  } else if (re->window == frame.iconify_button) {
    if ((re->x >= 0) && ((unsigned) re->x <= frame.button_w) &&
	(re->y >= 0) && ((unsigned) re->y <= frame.button_h)) {
      iconify();
    } else
      redrawIconifyButton(False);
  } else if (re->window == frame.close_button) {
    if ((re->x >= 0) && ((unsigned) re->x <= frame.button_w) &&
	(re->y >= 0) && ((unsigned) re->y <= frame.button_h))
      close();
    redrawCloseButton(False);
  }

  lainwm->ungrab();
}

void LainWMWindow::motionNotifyEvent(XMotionEvent *me) {
  if ((me->state & Button1Mask) && functions.move &&
      (frame.title == me->window || frame.label == me->window ||
       frame.handle == me->window || frame.window == me->window)) {
    if (! moving) {
      XGrabPointer(display, me->window, False, Button1MotionMask |
                   ButtonReleaseMask, GrabModeAsync, GrabModeAsync,
                   None, lainwm->getMoveCursor(), CurrentTime);

      if (windowmenu && windowmenu->isVisible())
        windowmenu->hide();

      moving = True;

      lainwm->maskWindowEvents(client.window, this);

      if (! screen->doOpaqueMove()) {
        lainwm->grab();

        frame.move_x = frame.x;
	frame.move_y = frame.y;
        frame.resize_w = frame.width + screen->getBorderWidth2x();
        frame.resize_h = ((shaded) ? frame.title_h : frame.height) +
          screen->getBorderWidth2x();

	screen->showPosition(frame.x, frame.y);

	XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		       frame.move_x, frame.move_y,
		       frame.resize_w, frame.resize_h);
      }
    } else if (moving) {
      int dx = me->x_root - frame.grab_x, dy = me->y_root - frame.grab_y;

      dx -= screen->getBorderWidth();
      dy -= screen->getBorderWidth();

      if (screen->getEdgeSnapThreshold()) {
        int drx = screen->getWidth() - (dx + frame.snap_w);

        if (dx > 0 && dx < drx && dx < screen->getEdgeSnapThreshold()) dx = 0;
	else if (drx > 0 && drx < screen->getEdgeSnapThreshold())
	  dx = screen->getWidth() - frame.snap_w;

        int dtty, dbby, dty, dby;
        switch (screen->getToolbarPlacement()) {
        case Toolbar::TopLeft:
        case Toolbar::TopCenter:
        case Toolbar::TopRight:
          dtty = screen->getToolbar()->getExposedHeight() +
	         screen->getBorderWidth();
          dbby = screen->getHeight();
          break;

        default:
          dtty = 0;
	  dbby = screen->getToolbar()->getY();
          break;
        }

        dty = dy - dtty;
        dby = dbby - (dy + frame.snap_h);

	if (dy > 0 && dty < screen->getEdgeSnapThreshold()) dy = dtty;
        else if (dby > 0 && dby < screen->getEdgeSnapThreshold())
          dy = dbby - frame.snap_h;
      }

      if (! screen->doOpaqueMove()) {
	XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		       frame.move_x, frame.move_y, frame.resize_w,
		       frame.resize_h);

	frame.move_x = dx;
	frame.move_y = dy;

	XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		       frame.move_x, frame.move_y, frame.resize_w,
		       frame.resize_h);
      } else
	configure(dx, dy, frame.width, frame.height);

      screen->showPosition(dx, dy);
    }
  } else if (functions.resize &&
	     (((me->state & Button1Mask) && (me->window == frame.right_grip ||
					     me->window == frame.left_grip)) ||
	      (me->state == (Mod1Mask | Button3Mask) &&
	                                     me->window == frame.window))) {
    Bool left = (me->window == frame.left_grip);

    if (! resizing) {
      XGrabPointer(display, me->window, False, ButtonMotionMask |
                   ButtonReleaseMask, GrabModeAsync, GrabModeAsync, None,
                   ((left) ? lainwm->getLowerLeftAngleCursor() :
                             lainwm->getLowerRightAngleCursor()),
                   CurrentTime);

      resizing = True;

      lainwm->grab();

      int gx, gy;
      frame.grab_x = me->x - screen->getBorderWidth();
      frame.grab_y = me->y - screen->getBorderWidth2x();
      frame.resize_x = frame.x;
      frame.resize_y = frame.y;
      frame.resize_w = frame.width + screen->getBorderWidth2x();
      frame.resize_h = frame.height + screen->getBorderWidth2x();

      if (left)
        left_fixsize(&gx, &gy);
      else
	right_fixsize(&gx, &gy);

      screen->showGeometry(gx, gy);

      XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		     frame.resize_x, frame.resize_y,
		     frame.resize_w, frame.resize_h);
    } else if (resizing) {
      XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		     frame.resize_x, frame.resize_y,
		     frame.resize_w, frame.resize_h);

      int gx, gy;

      frame.resize_h = frame.height + (me->y - frame.grab_y);
      if (frame.resize_h < 1) frame.resize_h = 1;

      if (left) {
        frame.resize_x = me->x_root - frame.grab_x;
        if (frame.resize_x > (signed) (frame.x + frame.width))
          frame.resize_x = frame.resize_x + frame.width - 1;

        left_fixsize(&gx, &gy);
      } else {
	frame.resize_w = frame.width + (me->x - frame.grab_x);
	if (frame.resize_w < 1) frame.resize_w = 1;

	right_fixsize(&gx, &gy);
      }

      XDrawRectangle(display, screen->getRootWindow(), screen->getOpGC(),
		     frame.resize_x, frame.resize_y,
		     frame.resize_w, frame.resize_h);

      screen->showGeometry(gx, gy);
    }
  }
}

#ifdef    SHAPE
void LainWMWindow::shapeEvent(XShapeEvent *) {
  if (lainwm->hasShapeExtensions()) {
    if (frame.shaped) {
      lainwm->grab();
      if (! validateClient()) return;
      XShapeCombineShape(display, frame.window, ShapeBounding,
			 frame.mwm_border_w, frame.y_border +
			 frame.mwm_border_w, client.window,
			 ShapeBounding, ShapeSet);

      int num = 1;
      XRectangle xrect[2];
      xrect[0].x = xrect[0].y = 0;
      xrect[0].width = frame.width;
      xrect[0].height = frame.y_border;

      if (decorations.handle) {
	xrect[1].x = 0;
	xrect[1].y = frame.y_handle;
	xrect[1].width = frame.width;
	xrect[1].height = frame.handle_h + screen->getBorderWidth();
	num++;
      }

      XShapeCombineRectangles(display, frame.window, ShapeBounding, 0, 0,
			      xrect, num, ShapeUnion, Unsorted);
      lainwm->ungrab();
    }
  }
}
#endif

Bool LainWMWindow::validateClient(void) {
  XSync(display, False);

  XEvent e;
  if (XCheckTypedWindowEvent(display, client.window, DestroyNotify, &e) ||
      XCheckTypedWindowEvent(display, client.window, UnmapNotify, &e)) {
    XPutBackEvent(display, &e);
    lainwm->ungrab();

    return False;
  }

  return True;
}

void LainWMWindow::restore(void) {
  XChangeSaveSet(display, client.window, SetModeDelete);
  XSelectInput(display, client.window, NoEventMask);

  restoreGravity();

  XUnmapWindow(display, frame.window);
  XUnmapWindow(display, client.window);

  XSetWindowBorderWidth(display, client.window, client.old_bw);
  XReparentWindow(display, client.window, screen->getRootWindow(),
                  client.x, client.y);
  XMapWindow(display, client.window);

  XFlush(display);
}

void LainWMWindow::timeout(void) {
  screen->getWorkspace(workspace_number)->raiseWindow(this);
}

void LainWMWindow::changeLainWMHints(LainWMHints *net) {
  if ((net->flags & AttribShaded) &&
      ((lainwm_attrib.attrib & AttribShaded) !=
       (net->attrib & AttribShaded)))
    shade();

  if ((net->flags & (AttribMaxVert | AttribMaxHoriz)) &&
      ((lainwm_attrib.attrib & (AttribMaxVert | AttribMaxHoriz)) !=
       (net->attrib & (AttribMaxVert | AttribMaxHoriz)))) {
    if (maximized) {
      maximize(0);
    } else {
      int m = 0;

      if ((net->flags & AttribMaxHoriz) && (net->flags & AttribMaxVert))
        m = ((net->attrib & (AttribMaxHoriz | AttribMaxVert)) ?  1 : 0);
      else if (net->flags & AttribMaxVert)
        m = ((net->attrib & AttribMaxVert) ? 2 : 0);
      else if (net->flags & AttribMaxHoriz)
        m = ((net->attrib & AttribMaxHoriz) ? 3 : 0);

      maximize(m);
    }
  }

  if ((net->flags & AttribOmnipresent) &&
      ((lainwm_attrib.attrib & AttribOmnipresent) !=
       (net->attrib & AttribOmnipresent)))
    stick();

  if ((net->flags & AttribWorkspace) &&
      (workspace_number != (signed) net->workspace)) {
    screen->reassociateWindow(this, net->workspace, True);

    if (screen->getCurrentWorkspaceID() != (signed) net->workspace) withdraw();
    else deiconify();
  }

  if (net->flags & AttribDecoration) {
    switch (net->decoration) {
    case DecorNone:
      decorations.titlebar = decorations.border = decorations.handle =
       decorations.iconify = decorations.maximize =
	  decorations.menu = False;
      functions.resize = functions.move = functions.iconify =
    functions.maximize = False;

      break;

    default:
    case DecorNormal:
      decorations.titlebar = decorations.border = decorations.handle =
       decorations.iconify = decorations.maximize =
	  decorations.menu = True;
      functions.resize = functions.move = functions.iconify =
    functions.maximize = True;

      break;

    case DecorTiny:
      decorations.titlebar = decorations.iconify = decorations.menu =
	    functions.move = functions.iconify = True;
      decorations.border = decorations.handle = decorations.maximize =
	functions.resize = functions.maximize = False;

      break;

    case DecorTool:
      decorations.titlebar = decorations.menu = functions.move = True;
      decorations.iconify = decorations.border = decorations.handle =
     decorations.maximize = functions.resize = functions.maximize =
	functions.iconify = False;

      break;
    }

    reconfigure();
  }
}

void LainWMWindow::upsize(void) {

  frame.bevel_w = screen->getBevelWidth();
  frame.mwm_border_w = screen->getFrameWidth() * decorations.border;

  if (i18n->multibyte())
    frame.title_h = (screen->getWindowStyle()->fontset_extents->
		     max_ink_extent.height +
		     (frame.bevel_w * 2) + 2) * decorations.titlebar;
  else
    frame.title_h = (screen->getWindowStyle()->font->ascent +
		     screen->getWindowStyle()->font->descent +
		     (frame.bevel_w * 2) + 2) * decorations.titlebar;

  frame.label_h = (frame.title_h - (frame.bevel_w * 2)) * decorations.titlebar;
  frame.button_w = frame.button_h = frame.label_h - 2;

  frame.y_border = (frame.title_h + screen->getBorderWidth()) * decorations.titlebar;
  frame.border_h = client.height + (frame.mwm_border_w * 2);

  frame.y_handle = frame.y_border + frame.border_h +
                   (screen->getBorderWidth() * decorations.handle);
  frame.handle_h = decorations.handle * screen->getHandleWidth();

  frame.grip_w = (frame.button_h * 2) * decorations.handle;
  frame.grip_h = screen->getHandleWidth() * decorations.handle;

  frame.width = client.width + (frame.mwm_border_w * 2);
  frame.height = frame.y_handle + frame.handle_h;

  frame.snap_w = frame.width + screen->getBorderWidth2x();
  frame.snap_h = frame.height + screen->getBorderWidth2x();
}

void LainWMWindow::downsize(void) {

  frame.y_handle = frame.height - frame.handle_h;
  frame.border_h = frame.y_handle - frame.y_border -
                   (screen->getBorderWidth() * decorations.handle);

  client.x = frame.x + frame.mwm_border_w + screen->getBorderWidth();
  client.y = frame.y + frame.y_border + frame.mwm_border_w +
             screen->getBorderWidth();

  client.width = frame.width - (frame.mwm_border_w * 2);
  client.height = frame.height - frame.y_border -
                  (frame.mwm_border_w * 2) - frame.handle_h -
                  (screen->getBorderWidth() * decorations.handle);

  frame.y_handle = frame.border_h + frame.y_border + screen->getBorderWidth();

  frame.snap_w = frame.width + screen->getBorderWidth2x();
  frame.snap_h = frame.height + screen->getBorderWidth2x();
}

void LainWMWindow::right_fixsize(int *gx, int *gy) {

  int dx = frame.resize_w - client.base_width - (frame.mwm_border_w * 2) -
    screen->getBorderWidth2x();
  int dy = frame.resize_h - frame.y_border - client.base_height -
    frame.handle_h - (screen->getBorderWidth() * 3) - (frame.mwm_border_w * 2);

  if (dx < (signed) client.min_width) dx = client.min_width;
  if (dy < (signed) client.min_height) dy = client.min_height;
  if ((unsigned) dx > client.max_width) dx = client.max_width;
  if ((unsigned) dy > client.max_height) dy = client.max_height;

  dx /= client.width_inc;
  dy /= client.height_inc;

  if (gx) *gx = dx;
  if (gy) *gy = dy;

  dx = (dx * client.width_inc) + client.base_width;
  dy = (dy * client.height_inc) + client.base_height;

  frame.resize_w = dx + (frame.mwm_border_w * 2) + screen->getBorderWidth2x();
  frame.resize_h = dy + frame.y_border + frame.handle_h +
                   (frame.mwm_border_w * 2) +  (screen->getBorderWidth() * 3);
}

void LainWMWindow::left_fixsize(int *gx, int *gy) {

  int dx = frame.x + frame.width - frame.resize_x - client.base_width -
    (frame.mwm_border_w * 2);
  int dy = frame.resize_h - frame.y_border - client.base_height -
    frame.handle_h - (screen->getBorderWidth() * 3) - (frame.mwm_border_w * 2);

  if (dx < (signed) client.min_width) dx = client.min_width;
  if (dy < (signed) client.min_height) dy = client.min_height;
  if ((unsigned) dx > client.max_width) dx = client.max_width;
  if ((unsigned) dy > client.max_height) dy = client.max_height;

  dx /= client.width_inc;
  dy /= client.height_inc;

  if (gx) *gx = dx;
  if (gy) *gy = dy;

  dx = (dx * client.width_inc) + client.base_width;
  dy = (dy * client.height_inc) + client.base_height;

  frame.resize_w = dx + (frame.mwm_border_w * 2) + screen->getBorderWidth2x();
  frame.resize_x = frame.x + frame.width - frame.resize_w +
                   screen->getBorderWidth2x();
  frame.resize_h = dy + frame.y_border + frame.handle_h +
                   (frame.mwm_border_w * 2) + (screen->getBorderWidth() * 3);
}
