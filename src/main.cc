// main.cc for LainWM - an X11 Window manager
// Copyright (c) 1997 - 2000 Brad Hughes (bhughes@tcac.net)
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

#include "../version.h"

#ifdef    HAVE_CONFIG_H
#  include "../config.h"
#endif

#include "i18n.hh"
#include "lainwm.hh"
#include "Paths.hh"

#ifdef    HAVE_STDIO_H
#  include <stdio.h>
#endif

#ifdef    STDC_HEADERS
#  include <stdlib.h>
#  include <string.h>
#endif

#ifdef    HAVE_UNISTD_H
#include <sys/types.h>
#endif

#ifdef    HAVE_SYS_PARAM_H
#  include <sys/param.h>
#endif

#ifndef   MAXPATHLEN
#define   MAXPATHLEN 255
#endif

int main(int argc, char **argv) {
  char *session_display = (char *) 0;
  char *rc_file = (char *) 0;

  NLSInit("lainwm.cat");

  int i;
  for (i = 1; i < argc; ++i) {
    if (! strcmp(argv[i], "-rc")) {

      if ((++i) >= argc) {
        fputs(i18n->getMessage(
#ifdef    NLS
				 mainSet, mainRCRequiresArg,
#else
				 0, 0,
#endif
				 "error: '-rc' requires and argument\n"), stderr);

        ::exit(1);
      }

      rc_file = argv[i];
    } else if (! strcmp(argv[i], "-display")) {

      if ((++i) >= argc) {
	fputs(i18n->getMessage(
#ifdef    NLS
				 mainSet, mainDISPLAYRequiresArg,
#else
				 0, 0,
#endif
				 "error: '-display' requires an argument\n"), stderr);

	::exit(1);
      }

      session_display = argv[i];
      char dtmp[MAXPATHLEN];
      sprintf(dtmp, "DISPLAY=%s", session_display);

      if (putenv(dtmp)) {
	fputs(i18n->
		getMessage(
#ifdef    NLS
			   mainSet, mainWarnDisplaySet,
#else
			   0, 0,
#endif
			   "warning: couldn't set environment variable 'DISPLAY'\n"), stderr);
	perror("putenv()");
      }
    } else if (! strcmp(argv[i], "-version")) {

      printf("LainWM %s : (c) 1997 - 2000 Brad Hughes\n\n",
             __lainwm_version);
      printf("dados:  %s\n", lainwm_datadir());
      printf("menu:   %s\n", lainwm_default_menu());
      printf("style:  %s\n\n", lainwm_default_style());

      ::exit(0);
    } else if (! strcmp(argv[i], "-help")) {

      printf(i18n->
	     getMessage(
#ifdef    NLS
			mainSet, mainUsage,
#else
			0, 0,
#endif
			"LainWM %s : (c) 1997 - 2000 Brad Hughes\n\n"
			"  -display <string>\t\tuse display connection.\n"
			"  -rc <string>\t\t\tuse alternate resource file.\n"
			"  -version\t\t\tdisplay version and exit.\n"
			"  -help\t\t\t\tdisplay this help text and exit.\n\n"),
	     __lainwm_version);

      printf(i18n->
	     getMessage(
#ifdef    NLS
			mainSet, mainCompileOptions,
#else
			0, 0,
#endif
			"Compile time options:\n"
			"  Debugging:\t\t\t%s\n"
			"  Interlacing:\t\t\t%s\n"
			"  Shape:\t\t\t%s\n"
			"  Slit:\t\t\t\t%s\n"
			"  8bpp Ordered Dithering:\t%s\n\n"),
#ifdef    DEBUG
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonYes,
#else
			      0, 0,
#endif
			      "yes"),
#else
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonNo,
#else
			      0, 0,
#endif
			      "no"),
#endif

#ifdef    INTERLACE
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonYes,
#else
			      0, 0,
#endif
			      "yes"),
#else
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonNo,
#else
			      0, 0,
#endif
			      "no"),
#endif

#ifdef    SHAPE
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonYes,
#else
			      0, 0,
#endif
			      "yes"),
#else
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonNo,
#else
			      0, 0,
#endif
			      "no"),
#endif

#ifdef    SLIT
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonYes,
#else
			      0, 0,
#endif
			      "yes"),
#else
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonNo,
#else
			      0, 0,
#endif
			      "no"),
#endif

#ifdef    ORDEREDPSEUDO
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonYes,
#else
			      0, 0,
#endif
			      "yes")
#else
	     i18n->getMessage(
#ifdef    NLS
			      CommonSet, CommonNo,
#else
			      0, 0,
#endif
			      "no")
#endif

	     );

      ::exit(0);
    }
  }

#ifdef    __EMX__
  _chdir2(getenv("X11ROOT"));
#endif

  LainWM lainwm(argc, argv, session_display, rc_file);
  lainwm.eventLoop();

  return(0);
}
