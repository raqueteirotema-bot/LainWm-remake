#ifndef LAINSHELL_BOOT_SEQUENCE_H
#define LAINSHELL_BOOT_SEQUENCE_H

#include <X11/Xlib.h>
#include <X11/Xutil.h>

void boot_sequence_run(Display *display, int screen, Window root,
                       XFontStruct *font);

void boot_sequence_install_background(Display *display, int screen,
                                       Window root);

#endif
