// needed for clock_gettime / nanosleep when compiling with -std=c99 or c11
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
void platform_present(const uint32_t *pixels) {
    // no copy: the image just looks at the caller's buffer
    g_img->data = (char *)pixels;

    // copy the whole image to the window's top-left corner
    // (display, drawable, gc, image, src x/y, dest x/y, width, height)
    XPutImage(g_dpy, g_win, g_gc, g_img, 0, 0, 0, 0, g_w, g_h);

    // XPutImage only queues the request, flush sends it to the server
    XFlush(g_dpy);
}

// needs the display and WM_DELETE_WINDOW atom
// `in` holds the held-down state between calls, we only change what happened
void platform_poll_events(Input *in) {
    // XPending = events already waiting, so this never blocks
    while (XPending(g_dpy) > 0) {
        XEvent ev;
        XNextEvent(g_dpy, &ev);

        switch (ev.type) {
        case KeyPress:
        case KeyRelease: {
            bool down = (ev.type == KeyPress);
            // index 0 = the key without shift, so 'w' and 'W' are the same
            KeySym key = XLookupKeysym(&ev.xkey, 0);
            switch (key) {
            case XK_w:      in->forward = down;  break;
            case XK_s:      in->back = down;     break;
            case XK_Left:   in->left = down;     break;
            case XK_Right:  in->right = down;    break;
            case XK_a:      in->strafe_l = down; break;
            case XK_d:      in->strafe_r = down; break;
            case XK_space:  in->fire = down;     break;
            case XK_e:      in->use = down;      break;
            case XK_Escape: if (down) in->quit = true; break;
            }
            break;
        }

        case FocusOut: {
            // a release that happens in another window never reaches us, so
            // forget all held keys or they would stay stuck (quit stays)
            bool quit = in->quit;
            memset(in, 0, sizeof *in);
            in->quit = quit;
            break;
        }

        case ClientMessage:
            // the close button, check it's really WM_DELETE_WINDOW
            if ((Atom)ev.xclient.data.l[0] == g_wm_delete)
                in->quit = true;
            break;
        }
    }
}

// destroys everything, reverse order of platform_init
void platform_shutdown(void) {
    // the pixels belong to the caller, without this XDestroyImage would
    // free() them
    g_img->data = NULL;
    XDestroyImage(g_img);
    XFreeGC(g_dpy, g_gc);
    XDestroyWindow(g_dpy, g_win);
    XCloseDisplay(g_dpy);
    g_img = NULL;
    g_dpy = NULL;
}

// seconds since some arbitrary point, never jumps backwards
double platform_time(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

// frame pacing, plain X11 has no vsync
void platform_sleep(double seconds) {
    if (seconds <= 0.0)
        return;
    struct timespec ts;
    ts.tv_sec = (time_t)seconds;
    ts.tv_nsec = (long)((seconds - (double)ts.tv_sec) * 1e9);
    nanosleep(&ts, NULL);
}
