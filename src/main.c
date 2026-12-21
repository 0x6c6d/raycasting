#include "platform.h"
#include <string.h>

int main(void) {
    Platform p;
    if (!platform_init(&p, "raycast", 320, 200, 3))
        return 1;

    while (p.running && !p.key_pressed[KEY_ESCAPE]) {
        platform_poll(&p);

        memset(p.pixels, 0, p.width * p.height * sizeof *p.pixels); // black
        for (int y = 90; y < 110; y++)
            for (int x = 150; x < 170; x++)
                p.pixels[y * p.width + x] = 0xFF0000; // red box

        platform_present(&p);
    }

    platform_shutdown(&p);
    return 0;
}
