/* h2-settings.c - the project's settings, as waterbox.config declares them.
 *
 * A C file because miniBox's settings reader is a C header. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <waterbox_settings.h>

#include "h2-driver.h"

void h2_settings_read(struct h2_settings *s)
{
	char value[64];
	s->start_time = wbx_setting_long("startTime", 946684800);
	s->random_seed = wbx_setting_ulong("randomSeed", 0);
	s->width = 640;
	s->height = 480;
	if (wbx_setting_str("resolution", value, sizeof value) > 0)
	{
		int w = 0, h = 0;
		if (sscanf(value, "%dx%d", &w, &h) == 2 && w >= 640 && h >= 480 && w <= H2_MAX_W && h <= H2_MAX_H)
		{
			s->width = w;
			s->height = h;
		}
	}
	s->heroes_speed = (int)wbx_setting_long("heroesSpeed", 4);
	s->ai_speed = (int)wbx_setting_long("aiSpeed", 4);
	s->battle_speed = (int)wbx_setting_long("battleSpeed", 4);
}
