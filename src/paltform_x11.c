#include "platform.h"
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stdlib.h>
#include <time.h>

static Display *g_dpy;   // pointer to connection
static Window g_win;     // window handle
static GC g_gc;          // graphics context
static XImage *g_img;    // image wrapper
static Atom g_wm_delete; // close-button atom
static int g_w, g_h;     // window size

// create display, window and graphics context
bool platform_init(int w, int h, const char *title) { return true; }

// needs display, window, graphics context and image to draw
void platform_present(const uint32_t *pixels);

// needs the display ad WM_DELETE_WINDOW atom
void platform_poll_events(Input *in);

// destroys everything
void platform_shutdown(void);

double platform_time(void);
void platform_sleep(double seconds);
