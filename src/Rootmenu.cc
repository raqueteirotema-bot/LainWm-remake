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

#include "lainwm.hh"
#include "Rootmenu.hh"
#include "Screen.hh"

#ifdef    HAVE_STDIO_H
#  include <stdio.h>
#endif

#ifdef    STDC_HEADERS
#  include <stdlib.h>
#  include <string.h>
#endif

#ifdef    HAVE_SYS_PARAM_H
#  include <sys/param.h>
#endif

#ifndef   MAXPATHLEN
#define   MAXPATHLEN 255
#endif

Rootmenu::Rootmenu(BScreen *scrn) : Basemenu(scrn) {
  screen = scrn;
  lainwm = screen->getLainWM();
}

void Rootmenu::itemSelected(int button, int index) {
  if (button == 1) {
    BasemenuItem *item = find(index);

    if (item->function()) {
      switch (item->function()) {
      case BScreen::Execute:
	if (item->exec()) {
#ifndef    __EMX__
	  char displaystring[MAXPATHLEN];
	  snprintf(displaystring, sizeof(displaystring), "DISPLAY=%s",
		  DisplayString(screen->getBaseDisplay()->getXDisplay()));
	  snprintf(displaystring + strlen(displaystring) - 1,
		   sizeof(displaystring) - strlen(displaystring) + 1, "%d",
		  screen->getScreenNumber());

	  bexec(item->exec(), displaystring);
#else
	  spawnlp(P_NOWAIT, "cmd.exe", "cmd.exe", "/c", item->exec(), NULL);
#endif
	}
	break;

      case BScreen::Restart:
	lainwm->restart();
	break;

      case BScreen::RestartOther:
	if (item->exec())
	  lainwm->restart(item->exec());
	break;

      case BScreen::Exit:
	lainwm->shutdown();
	break;

      case BScreen::SetStyle:
	if (item->exec())
	  lainwm->saveStyleFilename(item->exec());

      case BScreen::Reconfigure:
        lainwm->reconfigure();
	return;
      }

      if (! (screen->getRootmenu()->isTorn() || isTorn()) &&
	  item->function() != BScreen::Reconfigure &&
	  item->function() != BScreen::SetStyle)
	hide();
    }
  }
}
