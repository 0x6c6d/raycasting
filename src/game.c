#include "game.h"
#include <math.h>
#include <string.h>

#define MOVE_SPEED 3.0f // tiles per second
#define TURN_SPEED 2.5f // radians per second

void game_init(Game *g) {
    memset(g, 0, sizeof *g);

    // outer wall; fill in the interior later (or load from a file)
    for (int i = 0; i < MAP_W; i++)
        g->map[0][i] = g->map[MAP_H - 1][i] = 1;
    for (int j = 0; j < MAP_H; j++)
        g->map[j][0] = g->map[j][MAP_W - 1] = 1;

    g->player.x = MAP_W / 2.0f;
    g->player.y = MAP_H / 2.0f;
    g->player.angle = 0.0f;
}

int game_is_wall(const Game *g, float x, float y) {
    int tx = (int)floorf(x), ty = (int)floorf(y);
    if (tx < 0 || ty < 0 || tx >= MAP_W || ty >= MAP_H)
        return 1;
    return g->map[ty][tx] != 0;
}

void game_update(Game *g, const Platform *p, float dt) {
    Player *pl = &g->player;

    if (p->key_down[KEY_LEFT])  pl->angle -= TURN_SPEED * dt;
    if (p->key_down[KEY_RIGHT]) pl->angle += TURN_SPEED * dt;

    float step = 0.0f;
    if (p->key_down[KEY_UP])   step += MOVE_SPEED * dt;
    if (p->key_down[KEY_DOWN]) step -= MOVE_SPEED * dt;

    // move each axis separately so you slide along walls
    float nx = pl->x + cosf(pl->angle) * step;
    float ny = pl->y + sinf(pl->angle) * step;
    if (!game_is_wall(g, nx, pl->y)) pl->x = nx;
    if (!game_is_wall(g, pl->x, ny)) pl->y = ny;
}
