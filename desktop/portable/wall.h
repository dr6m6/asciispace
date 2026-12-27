#ifndef ASCIISPACE_WALL_H
#define ASCIISPACE_WALL_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// Single UI thread. One settings object shared by all displays.
// The first six fields are also used to migrate menu-only preferences.
typedef struct {
    int shape, coat, scale, speed, tracks, interact, pause;
    int fps;
    unsigned revision;
} WallSettings;
typedef struct {
    const unsigned char *data;
    int w,h,stride;
    int64_t key;
} WallPhoto;
// RGB888 input. Pixel data is borrowed only for the duration of a call.
int wall_set_scene(WallSettings *settings,const char *encoded,WallPhoto photo);
double wall_time(void);
int wall_frame(uint32_t *dst,int width,int crop,const char *encoded,WallPhoto photo,double time,int64_t utc);
WallSettings wall_defaults(void);
void wall_validate(WallSettings *settings);
int wall_nature(const WallSettings *settings);
int wall_interactive(const WallSettings *settings);

// Render each group as one submenu, a NULL group as a top-level toggle.
// ASCII labels. Disabled options have enabled == 0. No Quit item.
typedef struct {
    const char *group, *label;
    int checked, enabled;
} WallItem;
int wall_items(void);
WallItem wall_item(const WallSettings *settings, int index);
void wall_select(WallSettings *settings, int index);

// Pass screen pixel dimensions. Output capped at 1080p area internally.
// Call wall_draw on a timer (~30 Hz), including when paused.
// Returns 1 for a new frame (first draw always produces a frame).
typedef struct Wall Wall;
Wall *wall_create(int width, int height);
void wall_free(Wall *wall);
int wall_width(const Wall *wall);
int wall_height(const Wall *wall);
// Top-down XRGB8888 little-endian, stride = wall_width * 4.
// Pointer stable until wall_free. Reused in place on next draw.
const uint32_t *wall_pixels(const Wall *wall);
int wall_draw(Wall *wall, const WallSettings *settings);
// Sample pointer just before draw or when events arrive, after first frame.
// x, y = normalized 0..1 from top left. left/right = 0 or 1.
// Call wall_leave if pointer outside, inactive or obstructed by app.
void wall_pointer(Wall *wall, double x, double y, int left, int right);
void wall_leave(Wall *wall);
#ifdef __cplusplus
}
#endif
#endif
