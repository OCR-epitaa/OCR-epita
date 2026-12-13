/* Graphical interface: one row per step on the left, the selected step on
   the right. All the processing is in pipeline.c, this file only shows it.
   main is in main.c. */

#include <gtk/gtk.h>

#include "../include/gui.h"
#include "../include/pipeline.h"

#define OUT_DIR "out"
/* the original image, then one row per step */
#define ROWS (STEP_COUNT + 1)
/* size of the saved image for the steps drawn as text */
#define TEXT_VIEW_W 1200
#define TEXT_VIEW_H 800

struct Ui {
    GtkWidget *window;
    GtkWidget *steps;               /* GtkListBox, one row per step */
    GtkWidget *labels[ROWS];
    GtkWidget *view;                /* GtkDrawingArea */
    GtkWidget *status;
    GtkWidget *denoise;
    GtkWidget *contrast;
    GtkWidget *auto_deskew;
    GtkWidget *binarization;        /* GtkComboBoxText: global or adaptive */
    GtkWidget *angle;
    char *path;                     /* chosen image, g_free */
    GdkPixbuf *original;            /* the chosen image, in color */
    GdkPixbuf *pixbufs[STEP_COUNT]; /* the step images, ready to draw */
    const struct Network *net;      /* NULL: no recognition */
    struct PipelineResult result;
    int has_result;
    int row;                        /* 0: original, s + 1: step s */
};

/* colors of the found words */
static const double PALETTE[8][3] = {
    {0.90, 0.20, 0.20}, {0.10, 0.50, 0.90}, {0.20, 0.70, 0.30},
    {0.95, 0.60, 0.10}, {0.60, 0.30, 0.80}, {0.00, 0.65, 0.65},
    {0.85, 0.30, 0.60}, {0.50, 0.50, 0.10}
};

/* ---- small helpers ---- */

/* text of the bar at the bottom, printf style */
static void set_status(struct Ui *ui, const char *format, ...) {
    va_list args;
    va_start(args, format);
    char *text = g_strdup_vprintf(format, args);
    va_end(args);
    gtk_label_set_text(GTK_LABEL(ui->status), text);
    g_free(text);
}

/* 1 if the check box is ticked */
static int is_active(GtkWidget *toggle) {
    return gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle));
}

/* gray struct Image -> RGB pixbuf */
static GdkPixbuf *to_pixbuf(const struct Image *img) {
    GdkPixbuf *pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8,
            img->width, img->height);
    if (!pb) {
        return NULL;
    }
    int stride = gdk_pixbuf_get_rowstride(pb);
    guchar *pixels = gdk_pixbuf_get_pixels(pb);
    for (int y = 0; y < img->height; y++) {
        for (int x = 0; x < img->width; x++) {
            guchar value = img->pixels[(size_t)y * img->width + x];
            guchar *p = pixels + (size_t)y * stride + (size_t)x * 3;
            p[0] = value;
            p[1] = value;
            p[2] = value;
        }
    }
    return pb;
}

/* forgets the last run (its images and its pixbufs) */
static void clear_result(struct Ui *ui) {
    if (ui->has_result) {
        pipeline_free(&ui->result);
    }
    for (int s = 0; s < STEP_COUNT; s++) {
        if (ui->pixbufs[s]) {
            g_object_unref(ui->pixbufs[s]);
            ui->pixbufs[s] = NULL;
        }
    }
    ui->has_result = 0;
}

/* ---- drawing ---- */

/* gray text in the middle of the view */
static void draw_message(cairo_t *cr, int w, int h, const char *text) {
    cairo_text_extents_t ext;
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
            CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 18);
    cairo_text_extents(cr, text, &ext);
    cairo_set_source_rgb(cr, 0.4, 0.4, 0.4);
    cairo_move_to(cr, (w - ext.width) / 2 - ext.x_bearing, h / 2.0);
    cairo_show_text(cr, text);
}

/* draws pb as large as possible in w x h, keeping its ratio. cr is left
   in image coordinates (the caller saves and restores it), returns the
   scale */
static double draw_fitted(cairo_t *cr, GdkPixbuf *pb, int w, int h) {
    int pw = gdk_pixbuf_get_width(pb);
    int ph = gdk_pixbuf_get_height(pb);
    double scale = fmin((double)w / pw, (double)h / ph);
    cairo_translate(cr, (w - pw * scale) / 2, (h - ph * scale) / 2);
    cairo_scale(cr, scale, scale);
    gdk_cairo_set_source_pixbuf(cr, pb, 0, 0);
    /* sharp pixels when zoomed in, smooth when zoomed out */
    cairo_pattern_set_filter(cairo_get_source(cr),
            scale < 1 ? CAIRO_FILTER_GOOD : CAIRO_FILTER_NEAREST);
    cairo_paint(cr);
    return scale;
}

/* rectangle in image coordinates, 3 screen pixels wide at any zoom */
static void draw_box(cairo_t *cr, const struct GridBox *b, double scale,
        double red, double green, double blue) {
    cairo_set_source_rgb(cr, red, green, blue);
    cairo_set_line_width(cr, 3 / scale);
    cairo_rectangle(cr, b->x, b->y, b->w, b->h);
    cairo_stroke(cr);
}

/* text centered on (x, y) */
static void draw_centered(cairo_t *cr, const char *text, double x,
        double y) {
    cairo_text_extents_t ext;
    cairo_text_extents(cr, text, &ext);
    cairo_move_to(cr, x - ext.width / 2 - ext.x_bearing,
            y - ext.height / 2 - ext.y_bearing);
    cairo_show_text(cr, text);
}

/* a pill around the cells from (x0, y0) to (x1, y1), centers in pixels */
static void draw_circle(cairo_t *cr, double x0, double y0, double x1,
        double y1, double radius, const double *color) {
    double a = atan2(y1 - y0, x1 - x0);
    cairo_new_path(cr);
    cairo_arc(cr, x1, y1, radius, a - G_PI / 2, a + G_PI / 2);
    cairo_arc(cr, x0, y0, radius, a + G_PI / 2, a + 3 * G_PI / 2);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, color[0], color[1], color[2], 0.25);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, color[0], color[1], color[2]);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke(cr);
}

/* the grid and the word list as text, with the found words circled if
   solved is 1; unreadable letters ('?') are red */
static void draw_puzzle(cairo_t *cr, int w, int h,
        const struct PipelineResult *r, int solved) {
    const struct Grid *g = &r->grid;
    size_t longest = 0;
    for (size_t i = 0; i < r->words.count; i++) {
        size_t len = strlen(r->words.list[i]);
        longest = len > longest ? len : longest;
    }
    int lines = g->rows > (int)r->words.count ? g->rows
        : (int)r->words.count;
    double list_cells = longest * 0.7 + 2;
    double c = fmin((w - 40) / (g->cols + 1 + list_cells),
            (h - 40) / (double)lines);
    double ox = 20;
    double oy = 20;

    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);

    /* circles first, so the letters stay on top */
    for (size_t i = 0; solved && i < r->words.count; i++) {
        const struct Match *m = &r->matches[i];
        if (m->found) {
            draw_circle(cr, ox + (m->x0 + 0.5) * c, oy + (m->y0 + 0.5) * c,
                    ox + (m->x1 + 0.5) * c, oy + (m->y1 + 0.5) * c,
                    c * 0.42, PALETTE[i % 8]);
        }
    }

    cairo_set_source_rgb(cr, 0.8, 0.8, 0.8);
    cairo_set_line_width(cr, 1);
    cairo_rectangle(cr, ox, oy, g->cols * c, g->rows * c);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
            CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, c * 0.6);
    for (int y = 0; y < g->rows; y++) {
        for (int x = 0; x < g->cols; x++) {
            char letter[2] = {GRID_AT(g, y, x), '\0'};
            if (letter[0] == '?') {
                cairo_set_source_rgb(cr, 0.85, 0.1, 0.1);
            } else {
                cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
            }
            draw_centered(cr, letter, ox + (x + 0.5) * c,
                    oy + (y + 0.5) * c);
        }
    }

    /* the word list, each found word in the color of its circle */
    double lx = ox + (g->cols + 1) * c;
    cairo_set_font_size(cr, c * 0.5);
    for (size_t i = 0; i < r->words.count; i++) {
        if (!solved) {
            cairo_set_source_rgb(cr, 0.1, 0.1, 0.1);
        } else if (r->matches[i].found) {
            const double *color = PALETTE[i % 8];
            cairo_set_source_rgb(cr, color[0], color[1], color[2]);
        } else {
            cairo_set_source_rgb(cr, 0.6, 0.6, 0.6);
        }
        cairo_text_extents_t ext;
        cairo_text_extents(cr, r->words.list[i], &ext);
        cairo_move_to(cr, lx,
                oy + (i + 0.5) * c - ext.height / 2 - ext.y_bearing);
        cairo_show_text(cr, r->words.list[i]);
    }
}

/* draws the selected row in w x h, used for the screen and for saving */
static void draw_view(struct Ui *ui, cairo_t *cr, int w, int h) {
    cairo_set_source_rgb(cr, 0.93, 0.93, 0.93);
    cairo_paint(cr);
    if (ui->row == 0) {
        if (!ui->original) {
            draw_message(cr, w, h, "Open an image to start");
            return;
        }
        cairo_save(cr);
        draw_fitted(cr, ui->original, w, h);
        cairo_restore(cr);
        return;
    }
    int step = ui->row - 1;
    const struct PipelineResult *r = &ui->result;
    if (!ui->has_result) {
        draw_message(cr, w, h, "Press Run");
        return;
    }
    if (step == r->done) {
        char *text = g_strdup_printf("This step failed: %s", r->info[step]);
        draw_message(cr, w, h, text);
        g_free(text);
        return;
    }
    if (step > r->done) {
        draw_message(cr, w, h, "Not reached: an earlier step failed");
        return;
    }
    if (step == STEP_RECOGNIZED || step == STEP_SOLVED) {
        draw_puzzle(cr, w, h, r, step == STEP_SOLVED);
        return;
    }
    if (!ui->pixbufs[step]) {
        draw_message(cr, w, h, "Cannot display this step");
        return;
    }
    cairo_save(cr);
    double scale = draw_fitted(cr, ui->pixbufs[step], w, h);
    if (step == STEP_DETECTION) {
        draw_box(cr, &r->grid_box, scale, 0.9, 0.1, 0.1);
        draw_box(cr, &r->list_box, scale, 0.1, 0.3, 0.9);
    }
    cairo_restore(cr);
}

/* natural size of the selected row, 0 if there is nothing to show */
static int view_size(struct Ui *ui, int *w, int *h) {
    GdkPixbuf *pb = NULL;
    if (ui->row == 0) {
        pb = ui->original;
    } else if (ui->has_result && ui->row - 1 < ui->result.done) {
        int step = ui->row - 1;
        if (step == STEP_RECOGNIZED || step == STEP_SOLVED) {
            *w = TEXT_VIEW_W;
            *h = TEXT_VIEW_H;
            return 1;
        }
        pb = ui->pixbufs[step];
    }
    if (!pb) {
        return 0;
    }
    *w = gdk_pixbuf_get_width(pb);
    *h = gdk_pixbuf_get_height(pb);
    return 1;
}

/* ---- the step list ---- */

/* rewrites the text of every row: mark, name and info line */
static void update_rows(struct Ui *ui) {
    for (int i = 0; i < ROWS; i++) {
        int step = i - 1;
        const char *name = i == 0 ? "Original" : pipeline_step_name(step);
        const char *info = "";
        /* 0: done, 1: failed, 2: not run */
        int state = 2;
        if (i == 0) {
            state = ui->original ? 0 : 2;
            info = ui->original ? "loaded" : "open an image";
        } else if (ui->has_result && step < ui->result.done) {
            state = 0;
            info = ui->result.info[step];
        } else if (ui->has_result && step == ui->result.done) {
            state = 1;
            info = ui->result.info[step];
        }
        static const char *const COLORS[3] = {"#1b1b1b", "#c62828",
            "#9e9e9e"};
        static const char *const MARKS[3] = {"✓", "✗", "·"};
        char *markup = g_markup_printf_escaped(
                "<span foreground=\"%s\"><b>%s  %d. %s</b>\n"
                "<small>%s</small></span>",
                COLORS[state], MARKS[state], i, name, info);
        gtk_label_set_markup(GTK_LABEL(ui->labels[i]), markup);
        g_free(markup);
    }
}

/* refreshes the list, selects row and redraws the view */
static void show_row(struct Ui *ui, int row) {
    update_rows(ui);
    ui->row = row;
    gtk_list_box_select_row(GTK_LIST_BOX(ui->steps),
            gtk_list_box_get_row_at_index(GTK_LIST_BOX(ui->steps), row));
    gtk_widget_queue_draw(ui->view);
}

/* ---- callbacks ---- */

/* a click on a step: show it, and its info in the status bar */
static void on_row_selected(GtkListBox *box, GtkListBoxRow *row,
        gpointer data) {
    struct Ui *ui = data;
    (void)box;
    if (!row) {
        return;
    }
    ui->row = gtk_list_box_row_get_index(row);
    int step = ui->row - 1;
    if (ui->row > 0 && ui->has_result && step <= ui->result.done
            && step < STEP_COUNT) {
        set_status(ui, "%s: %s", pipeline_step_name(step),
                ui->result.info[step]);
    }
    gtk_widget_queue_draw(ui->view);
}

/* GTK asks the view to repaint itself */
static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer data) {
    draw_view(data, cr, gtk_widget_get_allocated_width(widget),
            gtk_widget_get_allocated_height(widget));
    return FALSE;
}

/* a new image was chosen: the previous run no longer applies */
static void on_file_set(GtkFileChooserButton *button, gpointer data) {
    struct Ui *ui = data;
    clear_result(ui);
    g_free(ui->path);
    ui->path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(button));
    if (ui->original) {
        g_object_unref(ui->original);
    }
    ui->original = ui->path ? gdk_pixbuf_new_from_file(ui->path, NULL)
        : NULL;
    if (ui->original) {
        set_status(ui, "Image loaded. Choose the options, then press Run.");
    } else {
        set_status(ui, "Cannot open this image.");
    }
    show_row(ui, 0);
}

/* Automatic deskew ticked or unticked */
static void on_auto_toggled(GtkToggleButton *button, gpointer data) {
    struct Ui *ui = data;
    /* the angle is only used when the automatic deskew is off */
    gtk_widget_set_sensitive(ui->angle,
            !gtk_toggle_button_get_active(button));
}

/* Run: every step, then shows the last one that worked or the failure */
static void on_run(GtkButton *button, gpointer data) {
    static int running = 0;
    struct Ui *ui = data;
    (void)button;
    /* a click during the run would start a second one inside the first */
    if (running) {
        return;
    }
    if (!ui->original) {
        set_status(ui, "Open an image first.");
        return;
    }
    running = 1;
    clear_result(ui);
    set_status(ui, "Running...");
    /* lets GTK draw the status before the work starts */
    while (gtk_events_pending()) {
        gtk_main_iteration();
    }
    struct PipelineOptions opt = {
        ui->path,
        is_active(ui->denoise),
        is_active(ui->contrast),
        is_active(ui->auto_deskew),
        gtk_spin_button_get_value(GTK_SPIN_BUTTON(ui->angle)),
        OUT_DIR,
        ui->net,
        gtk_combo_box_get_active(GTK_COMBO_BOX(ui->binarization))
    };
    int done = pipeline_run(&opt, &ui->result);
    ui->has_result = 1;
    for (int s = 0; s < done; s++) {
        if (ui->result.images[s]) {
            ui->pixbufs[s] = to_pixbuf(ui->result.images[s]);
        }
    }
    if (done == STEP_COUNT) {
        set_status(ui, "Done: %s.", ui->result.info[STEP_SOLVED]);
        show_row(ui, STEP_COUNT);
    } else {
        set_status(ui, "Stopped at step %d (%s): %s.", done + 1,
                pipeline_step_name(done), ui->result.info[done]);
        show_row(ui, done + 1);
    }
    running = 0;
}

/* Save: draws the selected step at its own size into a PNG */
static void on_save(GtkButton *button, gpointer data) {
    struct Ui *ui = data;
    (void)button;
    int w;
    int h;
    if (!view_size(ui, &w, &h)) {
        set_status(ui, "Nothing to save for this step.");
        return;
    }
    GtkWidget *dialog = gtk_file_chooser_dialog_new("Save the image",
            GTK_WINDOW(ui->window), GTK_FILE_CHOOSER_ACTION_SAVE,
            "_Cancel", GTK_RESPONSE_CANCEL, "_Save", GTK_RESPONSE_ACCEPT,
            NULL);
    GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
    gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);
    gtk_file_chooser_set_current_name(chooser,
            ui->row == STEP_COUNT ? "solved.png" : "step.png");
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        char *file = gtk_file_chooser_get_filename(chooser);
        cairo_surface_t *surface = cairo_image_surface_create(
                CAIRO_FORMAT_RGB24, w, h);
        cairo_t *cr = cairo_create(surface);
        draw_view(ui, cr, w, h);
        cairo_destroy(cr);
        cairo_status_t written = cairo_surface_write_to_png(surface, file);
        if (written == CAIRO_STATUS_SUCCESS) {
            set_status(ui, "Saved to %s.", file);
        } else {
            set_status(ui, "Could not save %s.", file);
        }
        cairo_surface_destroy(surface);
        g_free(file);
    }
    gtk_widget_destroy(dialog);
}

/* ---- window ---- */

/* adds child at the end of box, at its natural size */
static void pack(GtkWidget *box, GtkWidget *child) {
    gtk_box_pack_start(GTK_BOX(box), child, FALSE, FALSE, 0);
}

/* the line of controls at the top */
static GtkWidget *build_toolbar(struct Ui *ui) {
    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(bar), 8);

    GtkWidget *open = gtk_file_chooser_button_new("Open an image",
            GTK_FILE_CHOOSER_ACTION_OPEN);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "Images");
    gtk_file_filter_add_pixbuf_formats(filter);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(open), filter);
    gtk_widget_set_size_request(open, 220, -1);

    ui->denoise = gtk_check_button_new_with_label("Noise reduction");
    ui->contrast = gtk_check_button_new_with_label("Contrast");
    ui->auto_deskew = gtk_check_button_new_with_label("Automatic deskew");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ui->auto_deskew), TRUE);
    ui->binarization = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ui->binarization),
            "Black and white: adaptive (local)");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ui->binarization),
            "Black and white: global (Otsu)");
    gtk_combo_box_set_active(GTK_COMBO_BOX(ui->binarization), 0);
    ui->angle = gtk_spin_button_new_with_range(-180, 180, 0.5);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(ui->angle), 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->angle), 0);
    gtk_widget_set_sensitive(ui->angle, FALSE);

    GtkWidget *run = gtk_button_new_with_label("Run");
    GtkWidget *save = gtk_button_new_with_label("Save");

    pack(bar, open);
    pack(bar, ui->denoise);
    pack(bar, ui->contrast);
    pack(bar, ui->auto_deskew);
    pack(bar, ui->binarization);
    pack(bar, gtk_label_new("Angle"));
    pack(bar, ui->angle);
    pack(bar, run);
    gtk_box_pack_end(GTK_BOX(bar), save, FALSE, FALSE, 0);

    g_signal_connect(open, "file-set", G_CALLBACK(on_file_set), ui);
    g_signal_connect(ui->auto_deskew, "toggled",
            G_CALLBACK(on_auto_toggled), ui);
    g_signal_connect(run, "clicked", G_CALLBACK(on_run), ui);
    g_signal_connect(save, "clicked", G_CALLBACK(on_save), ui);
    return bar;
}

/* the list of steps on the left, one label per row */
static GtkWidget *build_step_list(struct Ui *ui) {
    ui->steps = gtk_list_box_new();
    gtk_widget_set_size_request(ui->steps, 260, -1);
    for (int i = 0; i < ROWS; i++) {
        GtkWidget *label = gtk_label_new(NULL);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        gtk_widget_set_margin_start(label, 10);
        gtk_widget_set_margin_end(label, 10);
        gtk_widget_set_margin_top(label, 6);
        gtk_widget_set_margin_bottom(label, 6);
        gtk_container_add(GTK_CONTAINER(ui->steps), label);
        ui->labels[i] = label;
    }
    g_signal_connect(ui->steps, "row-selected",
            G_CALLBACK(on_row_selected), ui);
    return ui->steps;
}

/* toolbar, then step list + view, then status bar */
static void build_window(struct Ui *ui) {
    ui->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(ui->window), "OCR Word Search Solver");
    gtk_window_set_default_size(GTK_WINDOW(ui->window), 1200, 800);
    g_signal_connect(ui->window, "destroy", G_CALLBACK(gtk_main_quit),
            NULL);

    ui->view = gtk_drawing_area_new();
    gtk_widget_set_hexpand(ui->view, TRUE);
    gtk_widget_set_vexpand(ui->view, TRUE);
    g_signal_connect(ui->view, "draw", G_CALLBACK(on_draw), ui);

    GtkWidget *middle = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    pack(middle, build_step_list(ui));
    pack(middle, gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_pack_start(GTK_BOX(middle), ui->view, TRUE, TRUE, 0);

    ui->status = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(ui->status), 0);
    gtk_label_set_ellipsize(GTK_LABEL(ui->status), PANGO_ELLIPSIZE_END);
    gtk_widget_set_margin_start(ui->status, 10);
    gtk_widget_set_margin_top(ui->status, 6);
    gtk_widget_set_margin_bottom(ui->status, 6);

    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    pack(main_box, build_toolbar(ui));
    pack(main_box, gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_box_pack_start(GTK_BOX(main_box), middle, TRUE, TRUE, 0);
    pack(main_box, gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    pack(main_box, ui->status);
    gtk_container_add(GTK_CONTAINER(ui->window), main_box);
}

void gui_init(int *argc, char ***argv) {
    gtk_init(argc, argv);
}

void gui_run(const struct Network *net, const char *weights) {
    /* static: the callbacks keep a pointer to it while the window lives */
    static struct Ui ui;

    memset(&ui, 0, sizeof(ui));
    ui.net = net;
    build_window(&ui);
    gtk_widget_show_all(ui.window);
    show_row(&ui, 0);
    if (ui.net) {
        set_status(&ui, "Open an image to start.");
    } else {
        set_status(&ui, "%s not found: train the network first "
                "(./train). Open an image to start.", weights);
    }
    gtk_main();

    clear_result(&ui);
    if (ui.original) {
        g_object_unref(ui.original);
    }
    g_free(ui.path);
}
