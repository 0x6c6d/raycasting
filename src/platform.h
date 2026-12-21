// platform.h — the only thing the game includes
#pragma once
#include <stdint.h>

enum { KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN,
       KEY_SPACE, KEY_ESCAPE, KEY_COUNT };

typedef struct {
    int running;
    int width, height;          // logical framebuffer
    uint32_t *pixels;           // 0x00RRGGBB
    int key_down[KEY_COUNT];    // held right now
    int key_pressed[KEY_COUNT]; // went down this frame
    int mouse_x, mouse_y, mouse_buttons;
} Platform;

int    platform_init(Platform *p, const char *title,
                     int w, int h, int scale);
void   platform_poll(Platform *p);     // pump events
void   platform_present(Platform *p);  // show pixels
double now_seconds(void);
void   platform_shutdown(Platform *p);
