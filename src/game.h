#pragma once
#include "platform.h"

static const float PI = 3.14159265358979323846f;

#define MAP_W 16
#define MAP_H 16

typedef struct {
    float x, y;  // position in map units (1.0 = one tile)
    float angle; // radians, 0 = facing +x
} Player;

typedef struct {
    int map[MAP_H][MAP_W]; // 0 = empty, >0 = wall type
    Player player;
} Game;

void game_init(Game *g);
void game_update(Game *g, const Platform *p, float dt);

// 1 if the tile at (x, y) is a wall or outside the map
int game_is_wall(const Game *g, float x, float y);
