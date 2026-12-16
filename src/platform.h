#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool forward, back, left, right, strafe_l, strafe_r, fire, use, quit;
} Input;

bool platform_init(int w, int h, const char *title);
void platform_poll_events(Input *in);
void platform_present(const uint32_t *pixels); /* w*h pixels */
double platform_time(void);                    /* seconds, monotonic */
void platform_sleep(double seconds);           /* frame pacing */
void platform_shutdown(void);
