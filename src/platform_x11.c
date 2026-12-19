#include "platform.h"
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static Display *g_dpy;   // connection to server
static Window g_win;     // window handle
static GC g_gc;          // graphics context
static XImage *g_img;    // image wrapper
static Atom g_wm_delete; // close-button atom
static int g_w, g_h;     // window size

// Mental Model
// X11 is client / server protocol (program is the client and the X server owns
// the screen) Xlib calls are request queued in a buffer

// create display, window and graphics context
bool platform_init(int w, int h, const char *title) {
    g_w = w;
    g_h = h;

    // open connection to X server
    g_dpy = XOpenDisplay(NULL);
    if (!g_dpy) {
        fprintf(stderr, "cannot open display\n");
        return false;
    }

    // returs screen number when the display was openen ("host:D.N -> .N is
    // screen number")
    int scr = DefaultScreen(g_dpy);
    // root window is the top-level window (other windows are descendants of it)
    Window root = RootWindow(g_dpy, scr);

    // our pixels are 32 bit (RGBA), so the screen has to be 24 or 32 bit deepQY
    Visual *vis = DefaultVisual(g_dpy, scr);
    int depth = DefaultDepth(g_dpy, scr);
    if (depth != 24 && depth != 32) {
        fprintf(stderr, "unsupported screen depth: %d\n", depth);
        XCloseDisplay(g_dpy);
        return false;
    }

    // create window (parent, x, y, w, h, border width, border colour, bg)
    g_win = XCreateSimpleWindow(g_dpy, root, 0, 0, g_w, g_h, 0,
                                BlackPixel(g_dpy, scr), BlackPixel(g_dpy, scr));
    XStoreName(g_dpy, g_win, title);

    // without this the server sends us no events at all
    XSelectInput(g_dpy, g_win, KeyPressMask | KeyReleaseMask | FocusChangeMask);

    // close button sends a ClientMessage instead of killing the connection
    g_wm_delete = XInternAtom(g_dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(g_dpy, g_win, &g_wm_delete, 1);

    // fixed size (tiling window managers would resize it otherwise)
    XSizeHints hints = {0};
    hints.flags = PMinSize | PMaxSize;
    hints.min_width = hints.max_width = g_w;
    hints.min_height = hints.max_height = g_h;
    XSetWMNormalHints(g_dpy, g_win, &hints);

    // held key = one press + one release, not a stream of fake pairs
    XkbSetDetectableAutoRepeat(g_dpy, True, NULL);

    // graphics context, defaults are fine
    g_gc = XCreateGC(g_dpy, g_win, 0, NULL);

    // data is NULL for now, platform_present points it at the caller's pixels
    g_img = XCreateImage(g_dpy, vis, depth, ZPixmap, 0, NULL, g_w, g_h, 32, 0);
    if (!g_img) {
        fprintf(stderr, "cannot create image\n");
        XFreeGC(g_dpy, g_gc);
        XDestroyWindow(g_dpy, g_win);
        XCloseDisplay(g_dpy);
        return false;
    }

    // show the window and send the queued requests to the server
    XMapWindow(g_dpy, g_win);
    XFlush(g_dpy);
    return true;
}

// needs display, window, graphics context and image to draw
void platform_present(const uint32_t *pixels) {}

// needs the display ad WM_DELETE_WINDOW atom
void platform_poll_events(Input *in);

// destroys everything
void platform_shutdown(void);

double platform_time(void);
void platform_sleep(double seconds);
