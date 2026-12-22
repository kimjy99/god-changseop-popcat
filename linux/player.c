#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef void Handle;
typedef void (*Callback)(void);

extern int gtk_init_check(int *, char ***);
extern Handle *gtk_window_new(int);
extern void gtk_window_set_title(Handle *, const char *);
extern void gtk_window_set_decorated(Handle *, int);
extern void gtk_window_set_resizable(Handle *, int);
extern void gtk_window_set_default_size(Handle *, int, int);
extern void gtk_window_set_keep_above(Handle *, int);
extern void gtk_window_set_position(Handle *, int);
extern void gtk_window_begin_move_drag(Handle *, int, int, int, uint32_t);
extern void gtk_widget_set_app_paintable(Handle *, int);
extern Handle *gtk_widget_get_screen(Handle *);
extern Handle *gtk_widget_get_display(Handle *);
extern void gtk_widget_set_visual(Handle *, Handle *);
extern void gtk_widget_add_events(Handle *, int);
extern int gtk_widget_get_allocated_width(Handle *);
extern int gtk_widget_get_allocated_height(Handle *);
extern void gtk_widget_show_all(Handle *);
extern void gtk_widget_queue_draw(Handle *);
extern void gtk_widget_destroy(Handle *);
extern void gtk_main(void);
extern void gtk_main_quit(void);

extern Handle *gdk_screen_get_rgba_visual(Handle *);
extern int gdk_screen_is_composited(Handle *);
extern unsigned long gdk_x11_display_get_type(void);
extern Handle *gdk_x11_display_get_xdisplay(Handle *);
extern int gdk_event_get_button(Handle *, unsigned *);
extern int gdk_event_get_root_coords(Handle *, double *, double *);
extern uint32_t gdk_event_get_time(Handle *);
extern int gdk_event_get_keyval(Handle *, unsigned *);
extern int gdk_event_get_keycode(Handle *, uint16_t *);

extern int g_type_check_instance_is_a(Handle *, unsigned long);
extern unsigned long g_signal_connect_data(Handle *, const char *, Callback, void *, Callback, int);
extern unsigned g_timeout_add(unsigned, int (*)(void *), void *);
extern int g_source_remove(unsigned);
extern int XQueryKeymap(Handle *, char [32]);

extern Handle *cairo_image_surface_create_for_data(unsigned char *, int, int, int, int);
extern int cairo_surface_status(Handle *);
extern void cairo_surface_destroy(Handle *);
extern void cairo_set_operator(Handle *, int);
extern void cairo_set_source_rgba(Handle *, double, double, double, double);
extern void cairo_set_source_surface(Handle *, Handle *, double, double);
extern void cairo_translate(Handle *, double, double);
extern void cairo_scale(Handle *, double, double);
extern void cairo_paint(Handle *);

extern const unsigned char closed_pixels[], open_pixels[];
enum { DIM=320, APP_PAINT_SOURCE=1, APP_PAINT_OVER=2, ARGB32=0 };
static unsigned char bitmap[2][DIM * DIM * 4];
static Handle *images[2], *window, *xdisplay;
static uint8_t held_keys[256];
static unsigned timer;
static int transparent, opened;
static uint64_t stay_open_until;

static void create_frame(unsigned index, const unsigned char *source) {
    for (size_t i=0;i<sizeof(bitmap[index]);i+=4) {
        unsigned alpha=source[i+3];
        bitmap[index][i]=(unsigned char)((source[i+2]*alpha+127)/255);
        bitmap[index][i+1]=(unsigned char)((source[i+1]*alpha+127)/255);
        bitmap[index][i+2]=(unsigned char)((source[i]*alpha+127)/255);
        bitmap[index][i+3]=(unsigned char)alpha;
    }
    images[index]=cairo_image_surface_create_for_data(bitmap[index],ARGB32,DIM,DIM,DIM*4);
}

static uint64_t milliseconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return (uint64_t)now.tv_sec*1000+(uint64_t)now.tv_nsec/1000000;
}

static void set_mouth(int pressed) {
    uint64_t now=milliseconds();
    if (pressed && !opened) stay_open_until=now+55;
    int next=pressed || now<stay_open_until;
    if (next!=opened) {
        opened=next;
        gtk_widget_queue_draw(window);
    }
}

static int paint(Handle *widget, Handle *context, void *state) {
    (void)state;
    double width=gtk_widget_get_allocated_width(widget), height=gtk_widget_get_allocated_height(widget);
    double side=width<height ? width : height;
    cairo_set_operator(context,APP_PAINT_SOURCE);
    cairo_set_source_rgba(context,.08,.09,.11,transparent ? 0.0 : 1.0);
    cairo_paint(context);
    cairo_set_operator(context,APP_PAINT_OVER);
    cairo_translate(context,(width-side)/2,(height-side)/2);
    cairo_scale(context,side/DIM,side/DIM);
    cairo_set_source_surface(context,images[opened],0,0);
    cairo_paint(context);
    return 0;
}

static int drag(Handle *widget, Handle *event, void *state) {
    (void)state;
    unsigned button;
    double x,y;
    if (!gdk_event_get_button(event,&button) || button!=1 ||
        !gdk_event_get_root_coords(event,&x,&y))
        return 0;
    gtk_window_begin_move_drag(widget,1,(int)x,(int)y,gdk_event_get_time(event));
    return 1;
}

static int tick(void *state) {
    (void)state;
    int down=0;
    if (xdisplay) {
        char bits[32]={0};
        XQueryKeymap(xdisplay,bits);
        for (unsigned i=0;i<sizeof(bits);i++) down |= !!bits[i];
    } else {
        // On Wayland these are the keys currently held in our own focused window.
        for (unsigned i=0;i<sizeof(held_keys);i++) down |= !!held_keys[i];
    }
    set_mouth(down);
    return 1;
}

static int press(Handle *widget, Handle *event, void *state) {
    (void)state;
    unsigned value;
    if (gdk_event_get_keyval(event,&value) && value==0xff1b) {
        gtk_widget_destroy(widget);
        return 1;
    }
    uint16_t code;
    if (!xdisplay && gdk_event_get_keycode(event,&code) && code<sizeof(held_keys)) {
        held_keys[code]=1;
        set_mouth(1);
    }
    return 0;
}

static int release(Handle *widget, Handle *event, void *state) {
    (void)widget;
    (void)state;
    uint16_t code;
    if (!xdisplay && gdk_event_get_keycode(event,&code) && code<sizeof(held_keys))
        held_keys[code]=0;
    return 0;
}

static int losing_focus(Handle *widget, Handle *event, void *state) {
    (void)widget;
    (void)event;
    (void)state;
    memset(held_keys,0,sizeof(held_keys));
    if (!xdisplay) {
        stay_open_until=0;
        set_mouth(0);
    }
    return 0;
}

static void close_window(Handle *widget, void *state) {
    (void)widget;
    (void)state;
    g_source_remove(timer);
    gtk_main_quit();
}

static int wayland_session(void) {
    const char *type=getenv("XDG_SESSION_TYPE");
    if (type && strcmp(type,"x11")==0) return 0;
    return (type && strcmp(type,"wayland")==0) || getenv("WAYLAND_DISPLAY")!=NULL;
}

int main(int argc, char **argv) {
    if (!gtk_init_check(&argc,&argv)) {
        fputs("Could not connect to a graphical desktop.\n",stderr);
        return 1;
    }
    create_frame(0,closed_pixels);
    create_frame(1,open_pixels);
    if (cairo_surface_status(images[0]) || cairo_surface_status(images[1])) {
        fputs("Could not initialize the avatar images.\n",stderr);
        cairo_surface_destroy(images[0]);
        cairo_surface_destroy(images[1]);
        return 1;
    }

    window=gtk_window_new(0);
    gtk_window_set_title(window,"신창섭");
    gtk_window_set_decorated(window,0);
    gtk_window_set_resizable(window,0);
    gtk_window_set_default_size(window,DIM,DIM);
    gtk_window_set_keep_above(window,1);
    gtk_window_set_position(window,1);
    gtk_widget_set_app_paintable(window,1);

    Handle *screen=gtk_widget_get_screen(window);
    Handle *visual=gdk_screen_get_rgba_visual(screen);
    transparent=visual && gdk_screen_is_composited(screen);
    if (transparent) gtk_widget_set_visual(window,visual);
    Handle *display=gtk_widget_get_display(window);
    if (!wayland_session() && g_type_check_instance_is_a(display,gdk_x11_display_get_type()))
        xdisplay=gdk_x11_display_get_xdisplay(display);

    gtk_widget_add_events(window,1<<8);
    g_signal_connect_data(window,"draw",(Callback)paint,NULL,NULL,0);
    g_signal_connect_data(window,"button-press-event",(Callback)drag,NULL,NULL,0);
    g_signal_connect_data(window,"key-press-event",(Callback)press,NULL,NULL,0);
    g_signal_connect_data(window,"key-release-event",(Callback)release,NULL,NULL,0);
    g_signal_connect_data(window,"focus-out-event",(Callback)losing_focus,NULL,NULL,0);
    g_signal_connect_data(window,"destroy",(Callback)close_window,NULL,NULL,0);
    timer=g_timeout_add(12,tick,NULL);
    gtk_widget_show_all(window);
    gtk_main();
    cairo_surface_destroy(images[0]);
    cairo_surface_destroy(images[1]);
    return 0;
}
