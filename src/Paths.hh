#ifndef LAINWM_PATHS_HH
#define LAINWM_PATHS_HH

#include <stddef.h>

const char *lainwm_datadir(void);
const char *lainwm_default_menu(void);
const char *lainwm_default_style(void);

int lainwm_expand_path(const char *in, char *out, size_t n);

#endif
