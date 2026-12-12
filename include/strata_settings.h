#ifndef STRATA_SETTINGS_H
#define STRATA_SETTINGS_H

typedef struct {
    int compact_terminal;
    int corner_radius;
    int show_status_hints;
} StrataSettings;

extern StrataSettings strata_settings;

void strata_settings_init(void);

#endif
