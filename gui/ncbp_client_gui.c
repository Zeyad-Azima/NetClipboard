#include "ncbp/ncbp.h"
#include <gtk/gtk.h>
#include <pthread.h>
#include <string.h>

typedef struct {
    ncbp_client_t  client;
    pthread_t     client_thread;
    int           client_running;

    GtkWidget    *window;
    GtkWidget    *btn_connect;
    GtkWidget    *btn_disconnect;
    GtkWidget    *entry_host;
    GtkWidget    *entry_port;
    GtkWidget    *entry_pass;
    GtkWidget    *entry_name;
    GtkWidget    *chk_tls;
    GtkWidget    *lbl_status;
    GtkWidget    *config_frame;

    GtkWidget    *radio_both;
    GtkWidget    *radio_send;
    GtkWidget    *radio_recv;

    GtkWidget    *peer_list;
    GtkListStore *peer_store;

    GtkWidget    *send_entry;
    GtkWidget    *btn_send;

    GtkWidget    *history_view;
    GtkTextBuffer *history_buf;
    GtkWidget    *log_view;
    GtkTextBuffer *log_buf;
} ClientApp;

static ClientApp app;

/* ---- CSS ---- */

static const char CSS[] =
    "window { background-color: #0c111b; }"

    ".card {"
    "  background-color: #141b2d;"
    "  border-radius: 16px;"
    "  border: 1px solid #1e2a42;"
    "  padding: 24px;"
    "}"
    ".card-tight { padding: 0; }"

    "headerbar {"
    "  background-color: #141b2d;"
    "  border-bottom: 1px solid #1e2a42;"
    "  padding: 8px 16px;"
    "  min-height: 48px;"
    "}"
    "headerbar label { color: #e2e8f0; }"
    "headerbar .title { font-size: 15px; font-weight: 700; color: #f1f5f9; }"

    "label { color: #94a3b8; font-size: 13px; }"
    ".section-title {"
    "  font-size: 11px; font-weight: 700; color: #64748b; letter-spacing: 1.2px;"
    "}"
    ".stat-value { font-size: 28px; font-weight: 800; color: #f1f5f9; }"
    ".stat-value-purple { font-size: 28px; font-weight: 800; color: #a78bfa; }"
    ".stat-value-cyan { font-size: 28px; font-weight: 800; color: #22d3ee; }"
    ".stat-value-green { font-size: 28px; font-weight: 800; color: #34d399; }"
    ".stat-label { font-size: 11px; font-weight: 600; color: #475569; letter-spacing: 0.5px; }"
    ".status-on { color: #34d399; font-weight: 700; font-size: 13px; }"
    ".status-off { color: #f87171; font-weight: 700; font-size: 13px; }"
    ".field-label { color: #64748b; font-size: 12px; font-weight: 600; }"

    "entry {"
    "  background-color: #0c111b;"
    "  color: #e2e8f0;"
    "  border: 1px solid #1e2a42;"
    "  border-radius: 10px;"
    "  padding: 10px 14px;"
    "  font-size: 13px;"
    "  caret-color: #a78bfa;"
    "}"
    "entry:focus { border-color: #8b5cf6; }"
    "entry:disabled { background-color: #141b2d; color: #475569; border-color: #1e2a42; }"

    ".btn-primary {"
    "  background: linear-gradient(180deg, #8b5cf6, #7c3aed);"
    "  color: white; border: none; border-radius: 10px;"
    "  padding: 10px 24px; font-size: 13px; font-weight: 700; min-height: 20px;"
    "}"
    ".btn-primary:hover { background: linear-gradient(180deg, #a78bfa, #8b5cf6); }"
    ".btn-primary:disabled { background: #1e2a42; color: #475569; }"

    ".btn-danger {"
    "  background: linear-gradient(180deg, #ef4444, #dc2626);"
    "  color: white; border: none; border-radius: 10px;"
    "  padding: 10px 24px; font-size: 13px; font-weight: 700; min-height: 20px;"
    "}"
    ".btn-danger:hover { background: linear-gradient(180deg, #f87171, #ef4444); }"
    ".btn-danger:disabled { background: #1e2a42; color: #475569; }"

    ".btn-send {"
    "  background: linear-gradient(180deg, #8b5cf6, #7c3aed);"
    "  color: white; border: none; border-radius: 10px;"
    "  padding: 10px 20px; font-size: 13px; font-weight: 700; min-height: 20px;"
    "}"
    ".btn-send:hover { background: linear-gradient(180deg, #a78bfa, #8b5cf6); }"
    ".btn-send:disabled { background: #1e2a42; color: #475569; }"

    "checkbutton check {"
    "  background: #0c111b; border: 2px solid #334155; border-radius: 6px;"
    "  min-width: 18px; min-height: 18px;"
    "}"
    "checkbutton check:checked { background: #8b5cf6; border-color: #8b5cf6; }"
    "checkbutton label { color: #94a3b8; font-size: 13px; }"

    "radiobutton radio {"
    "  background: #0c111b; border: 2px solid #334155;"
    "  min-width: 18px; min-height: 18px;"
    "}"
    "radiobutton radio:checked { background: #8b5cf6; border-color: #8b5cf6; }"
    "radiobutton label { color: #94a3b8; font-size: 13px; }"

    /* Mode buttons - styled as segmented control */
    ".mode-btn {"
    "  background: #0c111b; color: #94a3b8; border: 1px solid #1e2a42;"
    "  border-radius: 10px; padding: 8px 20px;"
    "  font-size: 12px; font-weight: 600; min-height: 16px;"
    "}"
    ".mode-btn:hover { background: #1e2a42; color: #e2e8f0; }"
    ".mode-btn:checked, .mode-btn-active {"
    "  background: #8b5cf6; color: white; border-color: #8b5cf6;"
    "}"

    "treeview {"
    "  background-color: #0c111b; color: #e2e8f0; font-size: 13px; border: none;"
    "}"
    "treeview:selected { background-color: #1e2a42; }"
    "treeview header button {"
    "  background: #141b2d; color: #64748b; border: none;"
    "  border-bottom: 1px solid #1e2a42;"
    "  padding: 10px 16px; font-size: 11px; font-weight: 700; letter-spacing: 0.5px;"
    "}"

    "scrollbar slider { background: #334155; border-radius: 100px; min-width: 6px; min-height: 6px; }"
    "scrollbar trough { background: transparent; }"
    "scrolledwindow { border: none; }"

    ".log-view { font-family: 'JetBrains Mono','Fira Code','SF Mono',monospace; font-size: 12px; }"
    ".log-view text { background-color: #0c111b; color: #34d399; }"

    ".history-view { font-family: 'JetBrains Mono','Fira Code','SF Mono',monospace; font-size: 12px; }"
    ".history-view text { background-color: #0c111b; color: #c4b5fd; }"
    ;

/* ---- Thread-safe logging ---- */

typedef struct { char text[1024]; } LogMsg;

static gboolean append_log_idle(gpointer data)
{
    LogMsg *lm = data;
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(app.log_buf, &end);
    gtk_text_buffer_insert(app.log_buf, &end, lm->text, -1);
    gtk_text_buffer_insert(app.log_buf, &end, "\n", 1);
    GtkTextMark *mark = gtk_text_buffer_get_insert(app.log_buf);
    gtk_text_buffer_get_end_iter(app.log_buf, &end);
    gtk_text_buffer_move_mark(app.log_buf, mark, &end);
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(app.log_view), mark);
    free(lm);
    return FALSE;
}

static void log_to_gui(const char *fmt, ...)
{
    LogMsg *lm = malloc(sizeof(LogMsg));
    if (!lm) return;
    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    int off = strftime(lm->text, sizeof(lm->text), "%H:%M:%S  ", tm_info);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(lm->text + off, sizeof(lm->text) - off, fmt, ap);
    va_end(ap);
    g_idle_add(append_log_idle, lm);
}

/* ---- Thread-safe clipboard history ---- */

typedef struct { char text[512]; char source[256]; } ClipMsg;

static gboolean append_clip_idle(gpointer data)
{
    ClipMsg *cm = data;
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(app.history_buf, &end);
    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    char ts[32];
    strftime(ts, sizeof(ts), "%H:%M:%S", tm_info);
    char line[1024];
    snprintf(line, sizeof(line), "[%s]  %s  \xe2\x86\x92  %s\n", ts, cm->source, cm->text);
    gtk_text_buffer_insert(app.history_buf, &end, line, -1);
    GtkTextMark *mark = gtk_text_buffer_get_insert(app.history_buf);
    gtk_text_buffer_get_end_iter(app.history_buf, &end);
    gtk_text_buffer_move_mark(app.history_buf, mark, &end);
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(app.history_view), mark);
    free(cm);
    return FALSE;
}

/* ---- Callbacks ---- */

static void on_clip_received(const char *text, size_t len,
                             const uint8_t source_id[NCBP_DEVICE_ID_LEN], void *user_data)
{
    (void)user_data;
    ClipMsg *cm = calloc(1, sizeof(*cm));
    if (!cm) return;
    size_t copy = len < sizeof(cm->text) - 1 ? len : sizeof(cm->text) - 1;
    memcpy(cm->text, text, copy);
    pthread_mutex_lock(&app.client.peers_lock);
    const char *name = NULL;
    for (int i = 0; i < app.client.peer_count; i++) {
        if (memcmp(app.client.peers[i].device_id, source_id, NCBP_DEVICE_ID_LEN) == 0) {
            name = app.client.peers[i].name; break;
        }
    }
    snprintf(cm->source, sizeof(cm->source), "%s", name ? name : "unknown");
    pthread_mutex_unlock(&app.client.peers_lock);
    g_idle_add(append_clip_idle, cm);
    log_to_gui("Clipboard received from %s (%zu bytes)", cm->source, len);
}

static void on_peer_changed(const uint8_t peer_id[NCBP_DEVICE_ID_LEN],
                            const char *name, int joined, void *user_data)
{
    (void)user_data; (void)peer_id;
    log_to_gui("Peer %s %s", name, joined ? "joined" : "left");
}

/* ---- Periodic peer list ---- */

typedef struct { char names[NCBP_MAX_CLIENTS][NCBP_MAX_DEVICE_NAME + 1]; int count; } PeerSnapshot;

static gboolean update_peers_idle(gpointer data)
{
    PeerSnapshot *snap = data;
    gtk_list_store_clear(app.peer_store);
    for (int i = 0; i < snap->count; i++) {
        GtkTreeIter iter;
        gtk_list_store_append(app.peer_store, &iter);
        gtk_list_store_set(app.peer_store, &iter,
                           0, TRUE, 1, TRUE, 2, snap->names[i], -1);
    }
    free(snap);
    return FALSE;
}

static gboolean poll_peers(gpointer data)
{
    (void)data;
    if (!app.client_running) return TRUE;
    PeerSnapshot *snap = calloc(1, sizeof(*snap));
    if (!snap) return TRUE;
    pthread_mutex_lock(&app.client.peers_lock);
    snap->count = app.client.peer_count;
    for (int i = 0; i < snap->count; i++)
        strncpy(snap->names[i], app.client.peers[i].name, NCBP_MAX_DEVICE_NAME);
    pthread_mutex_unlock(&app.client.peers_lock);
    g_idle_add(update_peers_idle, snap);
    return TRUE;
}

/* ---- Client thread ---- */

static void *client_thread_func(void *arg)
{
    (void)arg;
    if (ncbp_client_connect(&app.client) != 0) {
        log_to_gui("Connection failed");
        app.client_running = 0;
        return NULL;
    }
    log_to_gui("Connected! Session #%u", app.client.session_id);
    ncbp_client_run(&app.client);
    log_to_gui("Disconnected from server");
    app.client_running = 0;
    return NULL;
}

/* ---- Filters from checkboxes ---- */

static void apply_filters_from_tree(void)
{
    app.client.send_to_count = 0;
    app.client.recv_from_count = 0;
    GtkTreeIter iter;
    gboolean valid = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(app.peer_store), &iter);
    while (valid) {
        gboolean send_to, recv_from; gchar *name;
        gtk_tree_model_get(GTK_TREE_MODEL(app.peer_store), &iter,
                           0, &send_to, 1, &recv_from, 2, &name, -1);
        if (send_to && app.client.send_to_count < NCBP_MAX_CLIENTS)
            strncpy(app.client.send_to[app.client.send_to_count++], name, NCBP_MAX_DEVICE_NAME);
        if (recv_from && app.client.recv_from_count < NCBP_MAX_CLIENTS)
            strncpy(app.client.recv_from[app.client.recv_from_count++], name, NCBP_MAX_DEVICE_NAME);
        g_free(name);
        valid = gtk_tree_model_iter_next(GTK_TREE_MODEL(app.peer_store), &iter);
    }
    int total = gtk_tree_model_iter_n_children(GTK_TREE_MODEL(app.peer_store), NULL);
    if (app.client.send_to_count == total) app.client.send_to_count = 0;
    if (app.client.recv_from_count == total) app.client.recv_from_count = 0;
    log_to_gui("Filters updated: send-to=%d, recv-from=%d",
               app.client.send_to_count, app.client.recv_from_count);
}

static void on_send_toggled(GtkCellRendererToggle *cell, gchar *path, gpointer data)
{
    (void)cell; (void)data;
    GtkTreeIter iter;
    gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(app.peer_store), &iter, path);
    gboolean val;
    gtk_tree_model_get(GTK_TREE_MODEL(app.peer_store), &iter, 0, &val, -1);
    gtk_list_store_set(app.peer_store, &iter, 0, !val, -1);
    apply_filters_from_tree();
}

static void on_recv_toggled(GtkCellRendererToggle *cell, gchar *path, gpointer data)
{
    (void)cell; (void)data;
    GtkTreeIter iter;
    gtk_tree_model_get_iter_from_string(GTK_TREE_MODEL(app.peer_store), &iter, path);
    gboolean val;
    gtk_tree_model_get(GTK_TREE_MODEL(app.peer_store), &iter, 1, &val, -1);
    gtk_list_store_set(app.peer_store, &iter, 1, !val, -1);
    apply_filters_from_tree();
}

/* ---- Handlers ---- */

static void on_connect(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    const char *host = gtk_entry_get_text(GTK_ENTRY(app.entry_host));
    int port = atoi(gtk_entry_get_text(GTK_ENTRY(app.entry_port)));
    const char *pass = gtk_entry_get_text(GTK_ENTRY(app.entry_pass));
    const char *name = gtk_entry_get_text(GTK_ENTRY(app.entry_name));
    int use_tls = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.chk_tls));
    if (port <= 0) port = NCBP_DEFAULT_PORT;
    if (strlen(pass) == 0) pass = "netclipboard";
    if (strlen(name) == 0) name = "GTK-Client";

    if (ncbp_client_init(&app.client, host, port, pass, name, use_tls) != 0) {
        log_to_gui("Failed to initialize client");
        return;
    }
    app.client.interactive = 0;
    app.client.on_clip = on_clip_received;
    app.client.on_peer = on_peer_changed;

    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.radio_send)))
        app.client.mode = NCBP_MODE_SEND;
    else if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.radio_recv)))
        app.client.mode = NCBP_MODE_RECV;
    else
        app.client.mode = NCBP_MODE_BOTH;

    app.client_running = 1;
    pthread_create(&app.client_thread, NULL, client_thread_func, NULL);

    GtkStyleContext *ctx = gtk_widget_get_style_context(app.lbl_status);
    gtk_style_context_remove_class(ctx, "status-off");
    gtk_style_context_add_class(ctx, "status-on");
    gtk_label_set_text(GTK_LABEL(app.lbl_status), "CONNECTED");

    gtk_widget_set_sensitive(app.btn_connect, FALSE);
    gtk_widget_set_sensitive(app.btn_disconnect, TRUE);
    gtk_widget_set_sensitive(app.btn_send, TRUE);
    gtk_widget_set_sensitive(app.config_frame, FALSE);

    log_to_gui("Connecting to %s:%d as '%s'%s", host, port, name, use_tls ? " (TLS)" : "");
}

static void on_disconnect(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    ncbp_client_disconnect(&app.client);
    app.client_running = 0;

    GtkStyleContext *ctx = gtk_widget_get_style_context(app.lbl_status);
    gtk_style_context_remove_class(ctx, "status-on");
    gtk_style_context_add_class(ctx, "status-off");
    gtk_label_set_text(GTK_LABEL(app.lbl_status), "DISCONNECTED");

    gtk_widget_set_sensitive(app.btn_connect, TRUE);
    gtk_widget_set_sensitive(app.btn_disconnect, FALSE);
    gtk_widget_set_sensitive(app.btn_send, FALSE);
    gtk_widget_set_sensitive(app.config_frame, TRUE);
    gtk_list_store_clear(app.peer_store);
    log_to_gui("Disconnected");
}

static void on_send(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    const char *text = gtk_entry_get_text(GTK_ENTRY(app.send_entry));
    if (strlen(text) == 0) return;
    if (app.client.mode == NCBP_MODE_RECV) {
        log_to_gui("Cannot send in receive-only mode");
        return;
    }
    ncbp_client_send_clip(&app.client, text, strlen(text));
    log_to_gui("Sent clipboard (%zu bytes)", strlen(text));
    gtk_entry_set_text(GTK_ENTRY(app.send_entry), "");
}

static void on_send_activate(GtkWidget *w, gpointer data) { on_send(w, data); }

static void on_mode_changed(GtkToggleButton *btn, gpointer data)
{
    (void)data;
    if (!gtk_toggle_button_get_active(btn)) return;
    if (GTK_WIDGET(btn) == app.radio_send) app.client.mode = NCBP_MODE_SEND;
    else if (GTK_WIDGET(btn) == app.radio_recv) app.client.mode = NCBP_MODE_RECV;
    else app.client.mode = NCBP_MODE_BOTH;
    const char *m = app.client.mode == NCBP_MODE_SEND ? "send-only" :
                    app.client.mode == NCBP_MODE_RECV ? "receive-only" : "both";
    log_to_gui("Mode: %s", m);
}

static void on_destroy(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    if (app.client_running) { ncbp_client_disconnect(&app.client); app.client_running = 0; }
    gtk_main_quit();
}

/* ---- Helpers ---- */

static GtkWidget *make_card(void)
{
    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(frame), "card");
    return frame;
}

static GtkWidget *make_section_label(const char *text)
{
    GtkWidget *lbl = gtk_label_new(text);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "section-title");
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_margin_bottom(lbl, 4);
    return lbl;
}

static GtkWidget *make_field_label(const char *text)
{
    GtkWidget *lbl = gtk_label_new(text);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "field-label");
    gtk_widget_set_halign(lbl, GTK_ALIGN_END);
    gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
    return lbl;
}

/* ---- Main ---- */

int main(int argc, char **argv)
{
    gtk_init(&argc, &argv);
    memset(&app, 0, sizeof(app));
    ncbp_log_set_level(NCBP_LOG_DEBUG);

    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(), GTK_STYLE_PROVIDER(css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    /* Window + header bar */
    app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_default_size(GTK_WINDOW(app.window), 800, 760);
    g_signal_connect(app.window, "destroy", G_CALLBACK(on_destroy), NULL);

    GtkWidget *hbar = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(hbar), TRUE);
    GtkWidget *hbar_title = gtk_label_new("NCBP Client");
    gtk_style_context_add_class(gtk_widget_get_style_context(hbar_title), "title");
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(hbar), hbar_title);

    app.lbl_status = gtk_label_new("DISCONNECTED");
    gtk_style_context_add_class(gtk_widget_get_style_context(app.lbl_status), "status-off");
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hbar), app.lbl_status);
    GtkWidget *dot = gtk_label_new("\xe2\x97\x8f ");
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hbar), dot);
    gtk_window_set_titlebar(GTK_WINDOW(app.window), hbar);

    /* Main scrollable container */
    GtkWidget *scroll_main = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_main),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(app.window), scroll_main);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_start(vbox, 24);
    gtk_widget_set_margin_end(vbox, 24);
    gtk_widget_set_margin_top(vbox, 20);
    gtk_widget_set_margin_bottom(vbox, 20);
    gtk_container_add(GTK_CONTAINER(scroll_main), vbox);

    /* -- Connection card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("CONNECTION"), FALSE, FALSE, 0);
    app.config_frame = make_card();
    GtkWidget *cfg_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_start(cfg_box, 24);
    gtk_widget_set_margin_end(cfg_box, 24);
    gtk_widget_set_margin_top(cfg_box, 20);
    gtk_widget_set_margin_bottom(cfg_box, 20);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 12);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);

    gtk_grid_attach(GTK_GRID(grid), make_field_label("Server"), 0, 0, 1, 1);
    app.entry_host = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(app.entry_host), "127.0.0.1");
    gtk_widget_set_hexpand(app.entry_host, TRUE);
    gtk_grid_attach(GTK_GRID(grid), app.entry_host, 1, 0, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), make_field_label("Port"), 2, 0, 1, 1);
    app.entry_port = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(app.entry_port), "31337");
    gtk_entry_set_width_chars(GTK_ENTRY(app.entry_port), 8);
    gtk_grid_attach(GTK_GRID(grid), app.entry_port, 3, 0, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), make_field_label("Passphrase"), 0, 1, 1, 1);
    app.entry_pass = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(app.entry_pass), "netclipboard");
    gtk_entry_set_visibility(GTK_ENTRY(app.entry_pass), FALSE);
    gtk_widget_set_hexpand(app.entry_pass, TRUE);
    gtk_grid_attach(GTK_GRID(grid), app.entry_pass, 1, 1, 1, 1);

    gtk_grid_attach(GTK_GRID(grid), make_field_label("Device name"), 2, 1, 1, 1);
    app.entry_name = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(app.entry_name), "My-Laptop");
    gtk_grid_attach(GTK_GRID(grid), app.entry_name, 3, 1, 1, 1);

    app.chk_tls = gtk_check_button_new_with_label("TLS 1.3 encryption");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.chk_tls), TRUE);

    gtk_box_pack_start(GTK_BOX(cfg_box), grid, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cfg_box), app.chk_tls, FALSE, FALSE, 0);

    GtkWidget *act_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    app.btn_connect = gtk_button_new_with_label("Connect");
    gtk_style_context_add_class(gtk_widget_get_style_context(app.btn_connect), "btn-primary");
    app.btn_disconnect = gtk_button_new_with_label("Disconnect");
    gtk_style_context_add_class(gtk_widget_get_style_context(app.btn_disconnect), "btn-danger");
    gtk_widget_set_sensitive(app.btn_disconnect, FALSE);
    g_signal_connect(app.btn_connect, "clicked", G_CALLBACK(on_connect), NULL);
    g_signal_connect(app.btn_disconnect, "clicked", G_CALLBACK(on_disconnect), NULL);
    gtk_box_pack_start(GTK_BOX(act_box), app.btn_connect, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(act_box), app.btn_disconnect, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cfg_box), act_box, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(app.config_frame), cfg_box);
    gtk_box_pack_start(GTK_BOX(vbox), app.config_frame, FALSE, FALSE, 0);

    /* -- Mode card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("MODE"), FALSE, FALSE, 0);
    GtkWidget *mode_card = make_card();
    GtkWidget *mode_inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(mode_inner, 4);
    gtk_widget_set_margin_end(mode_inner, 4);
    gtk_widget_set_margin_top(mode_inner, 4);
    gtk_widget_set_margin_bottom(mode_inner, 4);

    app.radio_both = gtk_radio_button_new_with_label(NULL, "  Send + Receive  ");
    app.radio_send = gtk_radio_button_new_with_label_from_widget(
        GTK_RADIO_BUTTON(app.radio_both), "  Send Only  ");
    app.radio_recv = gtk_radio_button_new_with_label_from_widget(
        GTK_RADIO_BUTTON(app.radio_both), "  Receive Only  ");
    g_signal_connect(app.radio_both, "toggled", G_CALLBACK(on_mode_changed), NULL);
    g_signal_connect(app.radio_send, "toggled", G_CALLBACK(on_mode_changed), NULL);
    g_signal_connect(app.radio_recv, "toggled", G_CALLBACK(on_mode_changed), NULL);
    gtk_box_pack_start(GTK_BOX(mode_inner), app.radio_both, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mode_inner), app.radio_send, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mode_inner), app.radio_recv, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(mode_card), mode_inner);
    gtk_box_pack_start(GTK_BOX(vbox), mode_card, FALSE, FALSE, 0);

    /* -- Peers card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("PEERS"), FALSE, FALSE, 0);
    GtkWidget *peer_card = make_card();
    gtk_style_context_add_class(gtk_widget_get_style_context(peer_card), "card-tight");

    app.peer_store = gtk_list_store_new(3, G_TYPE_BOOLEAN, G_TYPE_BOOLEAN, G_TYPE_STRING);
    app.peer_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.peer_store));
    g_object_unref(app.peer_store);

    GtkCellRenderer *toggle_r;
    GtkTreeViewColumn *col;

    toggle_r = gtk_cell_renderer_toggle_new();
    g_object_set(toggle_r, "ypad", 8, "xpad", 16, NULL);
    g_signal_connect(toggle_r, "toggled", G_CALLBACK(on_send_toggled), NULL);
    col = gtk_tree_view_column_new_with_attributes("SEND TO", toggle_r, "active", 0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.peer_list), col);

    toggle_r = gtk_cell_renderer_toggle_new();
    g_object_set(toggle_r, "ypad", 8, "xpad", 16, NULL);
    g_signal_connect(toggle_r, "toggled", G_CALLBACK(on_recv_toggled), NULL);
    col = gtk_tree_view_column_new_with_attributes("RECV FROM", toggle_r, "active", 1, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.peer_list), col);

    GtkCellRenderer *text_r = gtk_cell_renderer_text_new();
    g_object_set(text_r, "ypad", 8, "xpad", 16, NULL);
    col = gtk_tree_view_column_new_with_attributes("DEVICE", text_r, "text", 2, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.peer_list), col);

    GtkWidget *scroll_peers = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll_peers), 110);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_peers),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll_peers), app.peer_list);
    gtk_container_add(GTK_CONTAINER(peer_card), scroll_peers);
    gtk_box_pack_start(GTK_BOX(vbox), peer_card, FALSE, FALSE, 0);

    /* -- Send card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("SEND CLIPBOARD"), FALSE, FALSE, 0);
    GtkWidget *send_card = make_card();
    GtkWidget *send_inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_set_margin_start(send_inner, 4);
    gtk_widget_set_margin_end(send_inner, 4);
    gtk_widget_set_margin_top(send_inner, 4);
    gtk_widget_set_margin_bottom(send_inner, 4);

    app.send_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(app.send_entry), "Type text and press Enter to send...");
    gtk_widget_set_hexpand(app.send_entry, TRUE);
    g_signal_connect(app.send_entry, "activate", G_CALLBACK(on_send_activate), NULL);

    app.btn_send = gtk_button_new_with_label("Send");
    gtk_style_context_add_class(gtk_widget_get_style_context(app.btn_send), "btn-send");
    gtk_widget_set_sensitive(app.btn_send, FALSE);
    g_signal_connect(app.btn_send, "clicked", G_CALLBACK(on_send), NULL);

    gtk_box_pack_start(GTK_BOX(send_inner), app.send_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(send_inner), app.btn_send, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(send_card), send_inner);
    gtk_box_pack_start(GTK_BOX(vbox), send_card, FALSE, FALSE, 0);

    /* -- Two-column: History + Log -- */
    GtkWidget *bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);

    /* History */
    GtkWidget *hist_col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_hexpand(hist_col, TRUE);
    gtk_box_pack_start(GTK_BOX(hist_col), make_section_label("CLIPBOARD HISTORY"), FALSE, FALSE, 0);
    GtkWidget *hist_card = make_card();
    gtk_style_context_add_class(gtk_widget_get_style_context(hist_card), "card-tight");

    app.history_buf = gtk_text_buffer_new(NULL);
    app.history_view = gtk_text_view_new_with_buffer(app.history_buf);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app.history_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app.history_view), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app.history_view), 16);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(app.history_view), 16);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(app.history_view), 12);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(app.history_view), 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(app.history_view), "history-view");

    GtkWidget *scroll_hist = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll_hist), 140);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_hist),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll_hist), app.history_view);
    gtk_container_add(GTK_CONTAINER(hist_card), scroll_hist);
    gtk_box_pack_start(GTK_BOX(hist_col), hist_card, TRUE, TRUE, 0);

    /* Log */
    GtkWidget *log_col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_hexpand(log_col, TRUE);
    gtk_box_pack_start(GTK_BOX(log_col), make_section_label("EVENT LOG"), FALSE, FALSE, 0);
    GtkWidget *log_card = make_card();
    gtk_style_context_add_class(gtk_widget_get_style_context(log_card), "card-tight");

    app.log_buf = gtk_text_buffer_new(NULL);
    app.log_view = gtk_text_view_new_with_buffer(app.log_buf);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app.log_view), 16);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(app.log_view), 16);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(app.log_view), 12);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(app.log_view), 12);
    gtk_style_context_add_class(gtk_widget_get_style_context(app.log_view), "log-view");

    GtkWidget *scroll_log = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll_log), 140);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_log),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll_log), app.log_view);
    gtk_container_add(GTK_CONTAINER(log_card), scroll_log);
    gtk_box_pack_start(GTK_BOX(log_col), log_card, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(bottom), hist_col, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(bottom), log_col, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), bottom, TRUE, TRUE, 0);

    g_timeout_add(2000, poll_peers, NULL);
    log_to_gui("NCBP Client ready");

    gtk_widget_show_all(app.window);
    gtk_main();
    return 0;
}
