#include "game.h"
#include "platform.h"

int main(void) {
    Platform p;
    Game g;

    if (!platform_init(&p, "raycaster", 320, 200, 2))
        return 1;
    game_init(&g);
    double prev = now_seconds();

    while (p.running) {
        // 1. TIME
        // calculate time between frames to have consistent moving speed
        double now = now_seconds();
        float dt = (float)(now - prev);
        prev = now;
        // prevents teleporting when the game stalls
        if (dt > 0.1f)
            dt = 0.1f;

        // 2. INPUT
        platform_poll(&p);
        // check for closing the game
        if (p.key_pressed[KEY_ESCAPE])
            p.running = 0;

        // 3. UPDATE
        game_update(&g, &p, dt);

        // 4. DRAW

        // 5. PRESENT
    }

    return 0;
}
