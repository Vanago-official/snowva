#pragma once
#include "config.h"

/* In-app settings panel (key 'o'). Every change applies live and is saved to the config file. */
struct settings_ui {
    int open;
    int sel;          /* selected row */
    int scroll;
    int editing;      /* typing a value */
    char buf[256];
    char msg[600];
};

enum {
    SETTINGS_NONE = 0,
    SETTINGS_CHANGED = 1, /* cfg was changed: re-apply it */
    SETTINGS_EDITOR = 2,  /* open the config in $EDITOR */
};

void settings_open(struct settings_ui *ui);
/* key: a KEY_* code if is_key, else a character (wide char). */
int settings_key(struct settings_ui *ui, struct config *cfg, const char *path, int key, int is_key);
void settings_draw(const struct settings_ui *ui, const struct config *cfg, const char *path);
