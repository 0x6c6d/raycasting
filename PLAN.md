# Wolfenstein-style Raycaster in C — Plan

Goal: a software-rendered, Wolfenstein 3D-like game in C. We write the pixels
ourselves and talk to the OS through our own thin platform layer. No SDL.

## Principles

- The engine only knows `platform.h`. It never includes X11 headers.
- Exactly one backend is compiled per build (`platform_x11.c` first). Other
  backends (Win32, Wayland, Cocoa, ...) can be added later without engine changes.
- One pixel buffer (`uint32_t`, 0xAARRGGBB), written by our own code.
- Each step ends with something you can run and see. Don't move on until it works.
- Keep it small: one feature per step, no speculative abstractions.

## Planned layout

```
raycasting/
  PLAN.md
  Makefile
  src/
    main.c            game loop, wiring
    platform.h        the interface (below); the "wrapper"
    platform_x11.c    X11 backend (only file that includes X11 headers)
    render.c/.h       raycaster, textures, sprites
    game.c/.h         player, map, collision, enemies
  assets/             textures (start with generated patterns, no files needed)
```

## Platform interface

```c
typedef struct {
    bool forward, back, left, right, strafe_l, strafe_r, fire, use, quit;
} Input;

bool   platform_init(int w, int h, const char *title);
void   platform_poll_events(Input *in);
void   platform_present(const uint32_t *pixels);   /* w*h pixels */
double platform_time(void);                        /* seconds, monotonic */
void   platform_sleep(double seconds);             /* frame pacing */
void   platform_shutdown(void);
```

Adding a backend later = implement these six functions in a new
`platform_<name>.c` and pick it in the Makefile.

## X11 backend notes

- Window: `XOpenDisplay`, `XCreateSimpleWindow`, `XMapWindow`; fixed-size window.
- Close button: register `WM_DELETE_WINDOW` via `XInternAtom` + `XSetWMProtocols`,
  otherwise closing the window kills the connection abruptly.
- Pixels: `XCreateImage` wrapping our buffer (24/32-bit depth, check the visual),
  shown with `XPutImage`. Optional later: MIT-SHM (`XShm*`) for speed.
- Keys: `KeyPress`/`KeyRelease` events, translate with `XLookupKeysym`. Call
  `XkbSetDetectableAutoRepeat` so held keys don't produce fake release/press pairs.
- Time: `clock_gettime(CLOCK_MONOTONIC)`. Pacing: `nanosleep` (no vsync in plain X11).
- Scaling: render at a low internal resolution (e.g. 320x200) and upscale
  by an integer factor ourselves in `platform_present`.
- Wayland: this runs through XWayland on a Wayland desktop. A native Wayland
  backend would be a separate, later backend.

## Prerequisites

```sh
sudo apt install build-essential libx11-dev
gcc ... -lX11 -lm
```

## Steps

### Phase 1: Platform and loop

1. **Window + framebuffer.** `platform.h`, `platform_x11.c`, Makefile, and a
   `main.c` that fills a gradient.
   *Done when:* the gradient shows and closing the window exits cleanly.
2. **Input.** Key state tracking in `platform_poll_events`.
   *Done when:* printing the `Input` flags shows correct press/hold/release.
3. **Game loop and delta time.** `platform_time`, `platform_sleep`, move a
   square.
   *Done when:* the square moves at the same speed regardless of frame rate.
4. **Integer upscaling.** Internal 320x200 buffer scaled to the window.

### Phase 2: 2D foundations

5. **Grid map + top-down view.** `int map[H][W]`, draw tiles, draw the player
   as a dot with a direction line. Rotate and move with WASD.
   *Done when:* you can walk around the 2D map.
6. **Collision.** Check the X and Y axes separately so you slide along walls.
   *Done when:* you cannot walk through walls or get stuck in corners.

### Phase 3: Raycasting

7. **DDA ray casting (debug view).** For each screen column, cast a ray with
   the DDA grid-stepping algorithm; draw the rays on the top-down map.
   *Done when:* rays stop exactly at walls.
8. **Flat-shaded 3D walls.** Strip height = `screen_h / perp_dist`. Use the
   perpendicular distance (not Euclidean) to avoid fisheye. Darken walls hit on
   the Y side for cheap depth cues.
   *Done when:* corridors look straight and 3D.
9. **Textured walls.** Compute `wallX` (hit position along the wall) and map it
   to a texture column. Start with a procedurally generated texture.
   *Done when:* bricks stay aligned as you move and turn.
10. **Floor and ceiling.** Flat colors first, then textured (per-row casting).
11. **Distance shading / fog.** Darken by distance.

### Phase 4: Game content

12. **Doors.** Door tiles that slide open and block movement when closed.
13. **Sprites.** Billboards (items, enemies): sort far to near, project to
    screen space, clip per column against a 1D depth buffer from the wall pass.
    *Done when:* sprites hide correctly behind walls.
14. **Enemies and shooting.** Simple state machine (idle, chase, attack, dead),
    line-of-sight via the DDA, hitscan weapon, health and ammo.
15. **HUD.** Weapon sprite, health, ammo, crosshair.
16. **Levels and game flow.** Load maps from text files, an exit tile, and
    next level or win screen.

### Phase 5: Polish (optional)

17. Mouse look (turning only): `XGrabPointer` / `XWarpPointer` in the backend,
    exposed as a new field in `Input`.
18. Sound: no library, so either ALSA directly (`libasound`) or skip it. This is
    the one place where dropping SDL costs real effort.
19. Performance pass: MIT-SHM for presenting, profile, LUT trig only if needed.
20. Second backend (Win32 or Wayland) to prove the interface holds.

## Next up: Doom-style techniques (after finishing this)

Line-segment maps instead of a grid, sectors with floor/ceiling heights, BSP
trees for front-to-back ordering, visplanes. See Fabien Sanglard's *Game Engine
Black Book: DOOM*.

## References

- Lode Vandevenne's raycasting tutorial: https://lodev.org/cgtutor/raycasting.html
- Fabien Sanglard, *Game Engine Black Book: DOOM*
- Permadi's raycasting tutorial
- Xlib manual (`man XCreateImage`, `man XPutImage`, `man XkbSetDetectableAutoRepeat`)
