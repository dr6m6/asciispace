#ifndef ASCIISPACE_HOST_H
#define ASCIISPACE_HOST_H
#include "wall.h"
#ifdef __cplusplus
extern "C" {
#endif

// All calls are on the QApplication thread. The platform owns the tray,
// display surfaces and timers. Qt owns the editor and its event loop.
WallSettings host_preferences(void); // read old menu-only settings for migration
int host_start(int smoke); // 1 ready, 0 already running, -1 startup failure
int host_at_login(void);
int host_wallpaper(int enabled); // 1 accepted, 0 on failure; idempotent
int host_autostart(int set); // -1 queries, 0 disables, 1 enables; returns actual 0/1 or -1 on error/unsupported
int host_check(void); // --smoke only, called after the visible editor closes, with wallpaper enabled
void host_finish(void);

// Callbacks to the portable studio.
const WallSettings *studio_settings(void);
int studio_enabled(void);
void studio_open(void);
void studio_updates(void);
void studio_quit(void);
void studio_select(int index);
void studio_toggle(void);
void studio_login(void);
void studio_error(const char *message);
#ifdef __cplusplus
}
#endif
#endif
