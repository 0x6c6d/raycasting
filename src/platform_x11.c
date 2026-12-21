// needed for clock_gettime when compiling with -std=c99 or c11
#define _POSIX_C_SOURCE 200809L

#include "platform.h"
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// X11 is client / server: we are the client, the server owns the screen.
// Xlib calls are queued requests, XFlush sends them.

static Display *g_dpy;     // connection to server
static Window g_win;       // window handle
static GC g_gc;            // graphics context
static XImage *g_img;      // wraps g_scaled
static Atom g_wm_delete;   // close-button atom
static int g_scale = 1;    // integer upscale factor
static uint32_t *g_scaled; // (w*scale) x (h*scale) buffer sent to the server

int platform_init(Platform *p, const char *title, int w, int h, int scale) {
    memset(p, 0, sizeof *p);
    if (w <= 0 || h <= 0)
        return 0;
    g_scale = scale < 1 ? 1 : scale;
    p->width = w;
    p->height = h;
    int ww = w * g_scale, wh = h * g_scale; // window size in real pixels

    g_dpy = XOpenDisplay(NULL);
    if (!g_dpy) {
        fprintf(stderr, "cannot open display\n");
        return 0;
    }
    int scr = DefaultScreen(g_dpy);
    Window root = RootWindow(g_dpy, scr);

    // our pixels are 32 bit, so the screen has to be 24 or 32 bit deep
    Visual *vis = DefaultVisual(g_dpy, scr);
    int depth = DefaultDepth(g_dpy, scr);
    if (depth != 24 && depth != 32) {
        fprintf(stderr, "unsupported screen depth: %d\n", depth);
        XCloseDisplay(g_dpy);
        return 0;
    }

    p->pixels = calloc((size_t)w * h, sizeof *p->pixels);
    g_scaled = calloc((size_t)ww * wh, sizeof *g_scaled);
    if (!p->pixels || !g_scaled) {
        fprintf(stderr, "out of memory\n");
        free(p->pixels);
        free(g_scaled);
        p->pixels = NULL;
        g_scaled = NULL;
        XCloseDisplay(g_dpy);
        return 0;
    }

    g_win = XCreateSimpleWindow(g_dpy, root, 0, 0, ww, wh, 0,
                                BlackPixel(g_dpy, scr), BlackPixel(g_dpy, scr));
    XStoreName(g_dpy, g_win, title);

    // without this the server sends us no events at all
    XSelectInput(g_dpy, g_win,
                 KeyPressMask | KeyReleaseMask | FocusChangeMask |
                     PointerMotionMask | ButtonPressMask | ButtonReleaseMask);

    // close button sends a ClientMessage instead of killing the connection
    g_wm_delete = XInternAtom(g_dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(g_dpy, g_win, &g_wm_delete, 1);

    // fixed size (tiling window managers would resize it otherwise)
    XSizeHints hints = {0};
    hints.flags = PMinSize | PMaxSize;
    hints.min_width = hints.max_width = ww;
    hints.min_height = hints.max_height = wh;
    XSetWMNormalHints(g_dpy, g_win, &hints);

    // held key = one press + one release, not a stream of fake pairs
    XkbSetDetectableAutoRepeat(g_dpy, True, NULL);

    g_gc = XCreateGC(g_dpy, g_win, 0, NULL);

    g_img = XCreateImage(g_dpy, vis, depth, ZPixmap, 0, (char *)g_scaled, ww,
                         wh, 32, 0);
    if (!g_img) {
        fprintf(stderr, "cannot create image\n");
        free(p->pixels);
        free(g_scaled);
        p->pixels = NULL;
        g_scaled = NULL;
        XFreeGC(g_dpy, g_gc);
        XDestroyWindow(g_dpy, g_win);
        XCloseDisplay(g_dpy);
        return 0;
    }

    XMapWindow(g_dpy, g_win);
    XFlush(g_dpy);
    p->running = 1;
    return 1;
}

static int key_index(KeySym k) {
    switch (k) {
    case XK_Left:   return KEY_LEFT;
    case XK_Right:  return KEY_RIGHT;
    case XK_Up:     return KEY_UP;
    case XK_Down:   return KEY_DOWN;
    case XK_space:  return KEY_SPACE;
    case XK_Escape: return KEY_ESCAPE;
    default:        return -1;
    }
}

// XPending = events already waiting, so this never blocks
void platform_poll(Platform *p) {
    memset(p->key_pressed, 0, sizeof p->key_pressed); // per-frame state

    while (XPending(g_dpy) > 0) {
        XEvent ev;
        XNextEvent(g_dpy, &ev);

        switch (ev.type) {
        case KeyPress:
        case KeyRelease: {
            int down = (ev.type == KeyPress);
            int k = key_index(XLookupKeysym(&ev.xkey, 0));
            if (k < 0)
                break;
            if (down && !p->key_down[k])
                p->key_pressed[k] = 1;
            p->key_down[k] = down;
            break;
        }

        case MotionNotify:
            p->mouse_x = ev.xmotion.x / g_scale; // logical coordinates
            p->mouse_y = ev.xmotion.y / g_scale;
            break;

        case ButtonPress:
        case ButtonRelease: {
            // buttons 1..3 = left, middle, right -> bits 0..2
            // (4/5 are the scroll wheel, ignored)
            unsigned b = ev.xbutton.button;
            if (b >= 1 && b <= 3) {
                if (ev.type == ButtonPress)
                    p->mouse_buttons |= 1 << (b - 1);
                else
                    p->mouse_buttons &= ~(1 << (b - 1));
            }
            break;
        }

        case FocusOut:
            // releases in another window never reach us: forget held keys
            memset(p->key_down, 0, sizeof p->key_down);
            p->mouse_buttons = 0;
            break;

        case ClientMessage:
            if ((Atom)ev.xclient.data.l[0] == g_wm_delete)
                p->running = 0;
            break;
        }
    }
}

// nearest-neighbour integer upscale of p->pixels into g_scaled, then send it
void platform_present(Platform *p) {
    int w = p->width, h = p->height, s = g_scale;
    size_t row_bytes = (size_t)w * s * sizeof(uint32_t);

    for (int y = 0; y < h; y++) {
        const uint32_t *src = p->pixels + (size_t)y * w;
        uint32_t *dst = g_scaled + (size_t)y * s * w * s;
        for (int x = 0; x < w; x++)
            for (int i = 0; i < s; i++)
                dst[x * s + i] = src[x];
        for (int j = 1; j < s; j++) // repeat the row s-1 more times
            memcpy(dst + (size_t)j * w * s, dst, row_bytes);
    }

    XPutImage(g_dpy, g_win, g_gc, g_img, 0, 0, 0, 0, w * s, h * s);
    XFlush(g_dpy);
}

void platform_shutdown(Platform *p) {
    // g_scaled is ours to free, keep XDestroyImage from free()ing it too
    g_img->data = NULL;
    XDestroyImage(g_img);
    XFreeGC(g_dpy, g_gc);
    XDestroyWindow(g_dpy, g_win);
    XCloseDisplay(g_dpy);
    free(g_scaled);
    free(p->pixels);
    g_img = NULL;
    g_dpy = NULL;
    g_scaled = NULL;
    p->pixels = NULL;
    p->running = 0;
}

// seconds since some arbitrary point, never jumps backwards
double now_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}
