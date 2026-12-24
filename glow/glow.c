// Diktui recording glow: a click-through layer-shell frame around the
// window that had focus when the dictation started.
#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <glib-unix.h>

#include <math.h>
#include <fcntl.h>
#include <stdint.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

typedef struct {
    double x, y, width, height;
    double monitor_x, monitor_y;
    double radius;
    double phase;
    double red, green, blue;
    const char *pcm;
    double levels[21];
    int indicator_x, indicator_y; // thousandths of the usable monitor area
    gboolean thinking, demo;
    GtkWidget *area;
} Glow;

static gboolean tick(gpointer data) {
    Glow *glow = data;
    glow->phase += 0.12;
    if (glow->demo) {
        for (int i = 0; i < 21; ++i)
            glow->levels[i] = fabs(sin(i * .76 - glow->phase) * sin(i * .16 + glow->phase * .4));
    } else if (glow->pcm && !glow->thinking) {
        int fd = open(glow->pcm, O_RDONLY | O_CLOEXEC);
        if (fd < 0) glow->thinking = TRUE;
        else {
            // 30 ms of the same mono 16 kHz stream used by the recognizer.
            int16_t samples[480];
            off_t end = lseek(fd, 0, SEEK_END);
            ssize_t n = pread(fd, samples, sizeof samples, MAX(0, end - (off_t)sizeof samples));
            close(fd);
            double energy = 0;
            int count = n > 0 ? n / sizeof *samples : 0;
            for (int i = 0; i < count; ++i) {
                double sample = GINT16_FROM_LE(samples[i]);
                energy += sample * sample;
            }
            double rms = sqrt(energy / MAX(1, count));
            double level = CLAMP(log1p(MAX(0.0, rms - 80) / 160) / 3.6, 0, 1);
            memmove(glow->levels, glow->levels + 1, 20 * sizeof(double));
            glow->levels[20] = MAX(level, glow->levels[19] * 0.62);
        }
    }
    gtk_widget_queue_draw(glow->area);
    return G_SOURCE_CONTINUE;
}

static gboolean quit_cb(gpointer data) {
    g_application_quit(G_APPLICATION(data));
    return G_SOURCE_REMOVE;
}

static void rounded_rect(cairo_t *cr, double x, double y, double width, double height, double radius) {
    double r = radius;
    if (r > width / 2)
        r = width / 2;
    if (r > height / 2)
        r = height / 2;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + width - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + width - r, y + height - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + height - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

static void draw(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data) {
    (void)area;
    Glow *glow = data;

    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0, 0, 0, 0);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    // A small live waveform, followed by three traveling dots during ASR.
    if (glow->pcm || glow->demo) {
        // Keep the center fixed when the waveform shrinks to three dots.
        const double cx = width / 2.0 + (glow->indicator_x - 500) * MAX(0, width - 178) / 1000.0;
        const double cy = height / 2.0 + (glow->indicator_y - 500) * MAX(0, height - 116) / 1000.0;
        const double half = glow->thinking ? 34 : 69;
        rounded_rect(cr, cx - half, cy - 20, 2 * half, 40, 20);
        cairo_set_source_rgba(cr, 0.035, 0.045, 0.065, 0.94);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, glow->red, glow->green, glow->blue, 0.5);
        cairo_set_line_width(cr, 1.2);
        cairo_stroke(cr);
        for (int i = 0; i < (glow->thinking ? 3 : 21); ++i) {
            double wave = glow->thinking ? (1 + sin(3 * glow->phase - i * 1.2)) / 2 : glow->levels[i];
            double dx = glow->thinking ? (i - 1) * 13 : (i - 10) * 5.3;
            double h = glow->thinking ? 6 : 3.4 + 22 * wave;
            double dy = glow->thinking ? 4 - 8 * wave : 0;
            double r = glow->thinking ? 3 : 1.7;
            rounded_rect(cr, cx + dx - r, cy + dy - h / 2, 2 * r, h, r);
            cairo_set_source_rgba(cr, glow->red, glow->green, glow->blue, 0.65 + wave * 0.35);
            cairo_fill(cr);
        }
        if (glow->thinking) return;
    }
    const double x = glow->x - glow->monitor_x;
    const double y = glow->y - glow->monitor_y;
    const double w = glow->width;
    const double h = glow->height;
    if (w <= 0 || h <= 0 || x > width || y > height || x + w < 0 || y + h < 0)
        return;

    const double pulse = 0.62 + 0.38 * sin(glow->phase);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    // Wide, faint strokes outside the tile read as a soft glow; the bright
    // stroke on the edge is the recording state.
    for (int ring = 8; ring >= 1; --ring) {
        const double spread = ring * 3.0;
        rounded_rect(cr, x - spread, y - spread, w + spread * 2, h + spread * 2,
                     glow->radius + spread);
        cairo_set_source_rgba(cr, glow->red, glow->green, glow->blue,
                              0.018 * pulse * (9 - ring));
        cairo_set_line_width(cr, 1.5 + ring * 1.1);
        cairo_stroke(cr);
    }

    rounded_rect(cr, x, y, w, h, glow->radius);
    cairo_set_source_rgba(cr, glow->red, glow->green, glow->blue, 0.9 * pulse);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke(cr);
}

static void parse_color(const char *text, Glow *glow) {
    unsigned int red = 0xff, green = 0xd6, blue = 0x0a;
    if (text && text[0] == '#' && strlen(text) >= 7)
        sscanf(text + 1, "%02x%02x%02x", &red, &green, &blue);
    glow->red = red / 255.0;
    glow->green = green / 255.0;
    glow->blue = blue / 255.0;
}

static GdkMonitor *monitor_for_point(double x, double y, double *offset_x, double *offset_y) {
    GdkDisplay *display = gdk_display_get_default();
    GListModel *monitors = gdk_display_get_monitors(display);
    const guint count = g_list_model_get_n_items(monitors);
    GdkMonitor *fallback = count > 0 ? g_list_model_get_item(monitors, 0) : NULL;

    for (guint index = 0; index < count; ++index) {
        GdkMonitor *monitor = g_list_model_get_item(monitors, index);
        GdkRectangle geometry;
        gdk_monitor_get_geometry(monitor, &geometry);
        if (x >= geometry.x && x < geometry.x + geometry.width
            && y >= geometry.y && y < geometry.y + geometry.height) {
            *offset_x = geometry.x;
            *offset_y = geometry.y;
            if (fallback && fallback != monitor)
                g_object_unref(fallback);
            return monitor;
        }
        g_object_unref(monitor);
    }

    if (fallback) {
        GdkRectangle geometry;
        gdk_monitor_get_geometry(fallback, &geometry);
        *offset_x = geometry.x;
        *offset_y = geometry.y;
    }
    return fallback;
}

static void activate(GtkApplication *app, gpointer data) {
    Glow *glow = data;
    if (!gtk_layer_is_supported()) {
        fprintf(stderr, "diktui-glow: layer shell is not available\n");
        g_application_quit(G_APPLICATION(app));
        return;
    }

    GtkWidget *window = gtk_application_window_new(app);
    gtk_window_set_decorated(GTK_WINDOW(window), FALSE);
    gtk_widget_add_css_class(window, "diktui-glow");
    gtk_layer_init_for_window(GTK_WINDOW(window));
    gtk_layer_set_namespace(GTK_WINDOW(window), "diktui-edge-glow");
    gtk_layer_set_layer(GTK_WINDOW(window), GTK_LAYER_SHELL_LAYER_OVERLAY);
    gtk_layer_set_anchor(GTK_WINDOW(window), GTK_LAYER_SHELL_EDGE_TOP, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(window), GTK_LAYER_SHELL_EDGE_BOTTOM, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(window), GTK_LAYER_SHELL_EDGE_LEFT, TRUE);
    gtk_layer_set_anchor(GTK_WINDOW(window), GTK_LAYER_SHELL_EDGE_RIGHT, TRUE);
    gtk_layer_set_exclusive_zone(GTK_WINDOW(window), -1);
    gtk_layer_set_keyboard_mode(GTK_WINDOW(window), GTK_LAYER_SHELL_KEYBOARD_MODE_NONE);

    GdkMonitor *monitor = monitor_for_point(glow->x, glow->y, &glow->monitor_x, &glow->monitor_y);
    if (monitor)
        gtk_layer_set_monitor(GTK_WINDOW(window), monitor);

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_string(css, "window.diktui-glow { background: transparent; }");
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(css),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    GtkWidget *area = gtk_drawing_area_new();
    glow->area = area;
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(area), draw, glow, NULL);
    gtk_widget_set_can_target(area, FALSE);
    gtk_widget_set_can_target(window, FALSE);
    gtk_window_set_child(GTK_WINDOW(window), area);
    gtk_window_present(GTK_WINDOW(window));
    GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
    cairo_region_t *empty = cairo_region_create();
    gdk_surface_set_input_region(surface, empty);
    cairo_region_destroy(empty);

    g_timeout_add(30, tick, glow);
}

int main(int argc, char **argv) {
    Glow glow = {.radius = 12, .indicator_x = 500, .indicator_y = 1000};
    long parent = 0;
    const char *color = "#FFD60A";

    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        const char *value = i + 1 < argc ? argv[i + 1] : NULL;
        if (!value)
            continue;
        if (!strcmp(arg, "--x")) glow.x = atof(value);
        else if (!strcmp(arg, "--y")) glow.y = atof(value);
        else if (!strcmp(arg, "--w")) glow.width = atof(value);
        else if (!strcmp(arg, "--h")) glow.height = atof(value);
        else if (!strcmp(arg, "--radius")) glow.radius = atof(value);
        else if (!strcmp(arg, "--demo")) glow.demo = TRUE;
        else if (!strcmp(arg, "--indicator-x")) glow.indicator_x = CLAMP(atoi(value), 0, 1000);
        else if (!strcmp(arg, "--indicator-y")) glow.indicator_y = CLAMP(atoi(value), 0, 1000);
        else if (!strcmp(arg, "--pcm")) glow.pcm = value;
        else if (!strcmp(arg, "--color")) color = value;
        else if (!strcmp(arg, "--parent")) parent = atol(value);
        else continue;
        ++i;
    }

    if (parent > 0) {
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (getppid() != parent)
            return 0;
    }

    parse_color(color, &glow);

    GtkApplication *app = gtk_application_new("com.diktui.glow", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(activate), &glow);
    g_unix_signal_add(SIGTERM, quit_cb, app);
    g_unix_signal_add(SIGINT, quit_cb, app);

    char *empty[] = {argv[0], NULL};
    const int status = g_application_run(G_APPLICATION(app), 1, empty);
    g_object_unref(app);
    return status;
}
