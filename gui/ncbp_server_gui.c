#include "ncbp/ncbp.h"
#include <gtk/gtk.h>
#include <pthread.h>
#include <string.h>

typedef struct {
    ncbp_server_t  server;
    ncbp_announcer_t announcer;
    int           mdns_active;
    pthread_t     server_thread;
    int           server_running;

    GtkWidget    *window;
    GtkWidget    *btn_start;
    GtkWidget    *btn_stop;
    GtkWidget    *entry_host;
    GtkWidget    *entry_port;
    GtkWidget    *entry_pass;
    GtkWidget    *chk_tls;
    GtkWidget    *chk_mdns;
    GtkWidget    *lbl_status;
    GtkWidget    *lbl_clients;
    GtkWidget    *lbl_port_val;
    GtkWidget    *lbl_tls_val;
    GtkWidget    *client_list;
    GtkListStore *client_store;
    GtkWidget    *log_view;
    GtkTextBuffer *log_buf;
    GtkWidget    *config_frame;
} ServerApp;

static ServerApp app;

/* ---- CSS ---- */

static const char CSS[] =
    /* Base */
    "window { background-color: #0c111b; }"
    ".main-container { padding: 0; }"

    /* Cards */
    ".card {"
    "  background-color: #141b2d;"
    "  border-radius: 16px;"
    "  border: 1px solid #1e2a42;"
    "  padding: 24px;"
    "  margin: 0;"
    "}"
    ".card-tight { padding: 0; }"

    /* Header bar */
    "headerbar {"
    "  background-color: #141b2d;"
    "  border-bottom: 1px solid #1e2a42;"
    "  padding: 8px 16px;"
    "  min-height: 48px;"
    "}"
    "headerbar label { color: #e2e8f0; }"
    "headerbar .title { font-size: 15px; font-weight: 700; color: #f1f5f9; }"

    /* Typography */
    "label { color: #94a3b8; font-size: 13px; }"
    ".section-title {"
    "  font-size: 11px;"
    "  font-weight: 700;"
    "  color: #64748b;"
    "  letter-spacing: 1.2px;"
    "}"
    ".stat-value { font-size: 32px; font-weight: 800; color: #f1f5f9; }"
    ".stat-value-cyan { font-size: 32px; font-weight: 800; color: #22d3ee; }"
    ".stat-value-green { font-size: 32px; font-weight: 800; color: #34d399; }"
    ".stat-label { font-size: 11px; font-weight: 600; color: #475569; letter-spacing: 0.5px; }"
    ".status-on { color: #34d399; font-weight: 700; font-size: 13px; }"
    ".status-off { color: #f87171; font-weight: 700; font-size: 13px; }"
    ".field-label { color: #64748b; font-size: 12px; font-weight: 600; }"

    /* Entries */
    "entry {"
    "  background-color: #0c111b;"
    "  color: #e2e8f0;"
    "  border: 1px solid #1e2a42;"
    "  border-radius: 10px;"
    "  padding: 10px 14px;"
    "  font-size: 13px;"
    "  caret-color: #818cf8;"
    "}"
    "entry:focus {"
    "  border-color: #6366f1;"
    "  box-shadow: 0 0 0 3px alpha(#6366f1, 0.15);"
    "}"
    "entry:disabled { background-color: #141b2d; color: #475569; border-color: #1e2a42; }"

    /* Primary button */
    ".btn-primary {"
    "  background: linear-gradient(180deg, #6366f1, #4f46e5);"
    "  color: white;"
    "  border: none;"
    "  border-radius: 10px;"
    "  padding: 10px 24px;"
    "  font-size: 13px;"
    "  font-weight: 700;"
    "  min-height: 20px;"
    "}"
    ".btn-primary:hover { background: linear-gradient(180deg, #818cf8, #6366f1); }"
    ".btn-primary:disabled { background: #1e2a42; color: #475569; }"

    /* Danger button */
    ".btn-danger {"
    "  background: linear-gradient(180deg, #ef4444, #dc2626);"
    "  color: white;"
    "  border: none;"
    "  border-radius: 10px;"
    "  padding: 10px 24px;"
    "  font-size: 13px;"
    "  font-weight: 700;"
    "  min-height: 20px;"
    "}"
    ".btn-danger:hover { background: linear-gradient(180deg, #f87171, #ef4444); }"
    ".btn-danger:disabled { background: #1e2a42; color: #475569; }"

    /* Checkbox/switch */
    "checkbutton { min-height: 24px; }"
    "checkbutton label { color: #94a3b8; font-size: 13px; }"
    "checkbutton check {"
    "  background: #0c111b;"
    "  border: 2px solid #334155;"
    "  border-radius: 6px;"
    "  min-width: 18px;"
    "  min-height: 18px;"
    "}"
    "checkbutton check:checked { background: #6366f1; border-color: #6366f1; }"

    /* TreeView */
    "treeview {"
    "  background-color: #0c111b;"
    "  color: #e2e8f0;"
    "  font-size: 13px;"
    "  border: none;"
    "}"
    "treeview:selected { background-color: #1e2a42; }"
    "treeview header button {"
    "  background: #141b2d;"
    "  color: #64748b;"
    "  border: none;"
    "  border-bottom: 1px solid #1e2a42;"
    "  padding: 10px 16px;"
    "  font-size: 11px;"
    "  font-weight: 700;"
    "  letter-spacing: 0.5px;"
    "}"

    /* Scrolled windows */
    "scrolledwindow { border: none; }"
    "scrollbar slider {"
    "  background: #334155;"
    "  border-radius: 100px;"
    "  min-width: 6px;"
    "  min-height: 6px;"
    "}"
    "scrollbar trough { background: transparent; }"

    /* Log view */
    ".log-view {"
    "  font-family: 'JetBrains Mono', 'Fira Code', 'SF Mono', monospace;"
    "  font-size: 12px;"
    "}"
    ".log-view text {"
    "  background-color: #0c111b;"
    "  color: #34d399;"
    "}"
    ;

/* ---- Thread-safe logging ---- */

typedef struct { char text[512]; } LogMsg;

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

/* ---- Periodic client list ---- */

typedef struct { char name[256]; uint32_t session; } PeerEntry;
typedef struct { PeerEntry peers[NCBP_MAX_CLIENTS]; int count; } PeerSnapshot;

static gboolean update_clients_idle(gpointer data)
{
    PeerSnapshot *snap = data;
    gtk_list_store_clear(app.client_store);
    for (int i = 0; i < snap->count; i++) {
        GtkTreeIter iter;
        gtk_list_store_append(app.client_store, &iter);
        char sess[32];
        snprintf(sess, sizeof(sess), "#%u", snap->peers[i].session);
        gtk_list_store_set(app.client_store, &iter,
                           0, snap->peers[i].name, 1, sess, 2, "Online", -1);
    }
    char lbl[64];
    snprintf(lbl, sizeof(lbl), "%d", snap->count);
    gtk_label_set_text(GTK_LABEL(app.lbl_clients), lbl);
    free(snap);
    return FALSE;
}

static gboolean poll_clients(gpointer data)
{
    (void)data;
    if (!app.server_running) return TRUE;
    PeerSnapshot *snap = calloc(1, sizeof(*snap));
    if (!snap) return TRUE;
    pthread_mutex_lock(&app.server.clients_lock);
    for (int i = 0; i < NCBP_MAX_CLIENTS; i++) {
        ncbp_client_slot_t *c = &app.server.clients[i];
        if (c->active && c->authenticated && snap->count < NCBP_MAX_CLIENTS) {
            strncpy(snap->peers[snap->count].name, c->device_name, 255);
            snap->peers[snap->count].session = c->session_id;
            snap->count++;
        }
    }
    pthread_mutex_unlock(&app.server.clients_lock);
    g_idle_add(update_clients_idle, snap);
    return TRUE;
}

static void *server_thread_func(void *arg)
{
    (void)arg;
    ncbp_server_start(&app.server);
    return NULL;
}

/* ---- Handlers ---- */

static void on_start(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    const char *host = gtk_entry_get_text(GTK_ENTRY(app.entry_host));
    int port = atoi(gtk_entry_get_text(GTK_ENTRY(app.entry_port)));
    const char *pass = gtk_entry_get_text(GTK_ENTRY(app.entry_pass));
    int use_tls = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.chk_tls));
    int use_mdns = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.chk_mdns));
    if (port <= 0) port = NCBP_DEFAULT_PORT;
    if (strlen(pass) == 0) pass = "netclipboard";

    if (ncbp_server_init(&app.server, host, port, pass, use_tls, NULL, NULL) != 0) {
        log_to_gui("Failed to initialize server");
        return;
    }

    app.server_running = 1;
    pthread_create(&app.server_thread, NULL, server_thread_func, NULL);

    if (use_mdns) {
        if (ncbp_announcer_init(&app.announcer, "NCBP-Server", (uint16_t)port, 1) == 0) {
            app.mdns_active = 1;
            ncbp_announcer_send(&app.announcer);
            log_to_gui("mDNS service announced");
        }
    }

    GtkStyleContext *ctx = gtk_widget_get_style_context(app.lbl_status);
    gtk_style_context_remove_class(ctx, "status-off");
    gtk_style_context_add_class(ctx, "status-on");
    gtk_label_set_text(GTK_LABEL(app.lbl_status), "RUNNING");

    char pstr[16]; snprintf(pstr, sizeof(pstr), "%d", port);
    gtk_label_set_text(GTK_LABEL(app.lbl_port_val), pstr);
    gtk_label_set_text(GTK_LABEL(app.lbl_tls_val), use_tls ? "Enabled" : "Off");

    GtkStyleContext *tctx = gtk_widget_get_style_context(app.lbl_tls_val);
    gtk_style_context_remove_class(tctx, use_tls ? "status-off" : "status-on");
    gtk_style_context_add_class(tctx, use_tls ? "status-on" : "status-off");

    gtk_widget_set_sensitive(app.btn_start, FALSE);
    gtk_widget_set_sensitive(app.btn_stop, TRUE);
    gtk_widget_set_sensitive(app.config_frame, FALSE);
    log_to_gui("Server started on %s:%d%s", host, port, use_tls ? " (TLS)" : "");
}

static void on_stop(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    ncbp_server_stop(&app.server);
    app.server_running = 0;
    if (app.mdns_active) { ncbp_announcer_close(&app.announcer); app.mdns_active = 0; }

    GtkStyleContext *ctx = gtk_widget_get_style_context(app.lbl_status);
    gtk_style_context_remove_class(ctx, "status-on");
    gtk_style_context_add_class(ctx, "status-off");
    gtk_label_set_text(GTK_LABEL(app.lbl_status), "STOPPED");

    gtk_widget_set_sensitive(app.btn_start, TRUE);
    gtk_widget_set_sensitive(app.btn_stop, FALSE);
    gtk_widget_set_sensitive(app.config_frame, TRUE);
    gtk_list_store_clear(app.client_store);
    gtk_label_set_text(GTK_LABEL(app.lbl_clients), "0");
    log_to_gui("Server stopped");
}

static void on_destroy(GtkWidget *w, gpointer data)
{
    (void)w; (void)data;
    if (app.server_running) { ncbp_server_stop(&app.server); app.server_running = 0; }
    if (app.mdns_active) ncbp_announcer_close(&app.announcer);
    gtk_main_quit();
}

/* ---- Helpers ---- */

static GtkWidget *make_card(void)
{
    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_NONE);
    GtkStyleContext *ctx = gtk_widget_get_style_context(frame);
    gtk_style_context_add_class(ctx, "card");
    return frame;
}

static GtkWidget *make_stat_card(const char *label, GtkWidget **value_label, const char *initial, const char *value_class)
{
    GtkWidget *card = make_card();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);

    GtkWidget *lbl = gtk_label_new(label);
    GtkStyleContext *lctx = gtk_widget_get_style_context(lbl);
    gtk_style_context_add_class(lctx, "stat-label");
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);

    *value_label = gtk_label_new(initial);
    GtkStyleContext *vctx = gtk_widget_get_style_context(*value_label);
    gtk_style_context_add_class(vctx, value_class);
    gtk_widget_set_halign(*value_label, GTK_ALIGN_START);

    gtk_box_pack_start(GTK_BOX(box), lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), *value_label, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(card), box);
    return card;
}

static GtkWidget *make_section_label(const char *text)
{
    GtkWidget *lbl = gtk_label_new(text);
    GtkStyleContext *ctx = gtk_widget_get_style_context(lbl);
    gtk_style_context_add_class(ctx, "section-title");
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_margin_bottom(lbl, 4);
    return lbl;
}

static GtkWidget *make_field_label(const char *text)
{
    GtkWidget *lbl = gtk_label_new(text);
    GtkStyleContext *ctx = gtk_widget_get_style_context(lbl);
    gtk_style_context_add_class(ctx, "field-label");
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
    gtk_window_set_default_size(GTK_WINDOW(app.window), 780, 680);
    g_signal_connect(app.window, "destroy", G_CALLBACK(on_destroy), NULL);

    GtkWidget *hbar = gtk_header_bar_new();
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(hbar), TRUE);
    GtkWidget *hbar_title = gtk_label_new("NCBP Server");
    GtkStyleContext *htctx = gtk_widget_get_style_context(hbar_title);
    gtk_style_context_add_class(htctx, "title");
    gtk_header_bar_set_custom_title(GTK_HEADER_BAR(hbar), hbar_title);

    app.lbl_status = gtk_label_new("STOPPED");
    GtkStyleContext *sctx = gtk_widget_get_style_context(app.lbl_status);
    gtk_style_context_add_class(sctx, "status-off");
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hbar), app.lbl_status);
    GtkWidget *dot = gtk_label_new("\xe2\x97\x8f ");
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hbar), dot);

    gtk_window_set_titlebar(GTK_WINDOW(app.window), hbar);

    /* Main vertical layout */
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

    /* -- Stats row -- */
    GtkWidget *stats_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(stats_box), TRUE);

    GtkWidget *stat1 = make_stat_card("CLIENTS", &app.lbl_clients, "0", "stat-value-cyan");
    GtkWidget *stat2 = make_stat_card("PORT", &app.lbl_port_val, "31337", "stat-value");
    GtkWidget *stat3 = make_stat_card("TLS", &app.lbl_tls_val, "Enabled", "stat-value-green");

    gtk_box_pack_start(GTK_BOX(stats_box), stat1, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(stats_box), stat2, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(stats_box), stat3, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), stats_box, FALSE, FALSE, 0);

    /* -- Configuration card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("CONFIGURATION"), FALSE, FALSE, 0);
    app.config_frame = make_card();
    GtkWidget *cfg_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_margin_start(cfg_box, 24);
    gtk_widget_set_margin_end(cfg_box, 24);
    gtk_widget_set_margin_top(cfg_box, 20);
    gtk_widget_set_margin_bottom(cfg_box, 20);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 12);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);

    gtk_grid_attach(GTK_GRID(grid), make_field_label("Bind address"), 0, 0, 1, 1);
    app.entry_host = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(app.entry_host), "0.0.0.0");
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
    gtk_grid_attach(GTK_GRID(grid), app.entry_pass, 1, 1, 3, 1);

    GtkWidget *opt_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 24);
    app.chk_tls = gtk_check_button_new_with_label("TLS 1.3 encryption");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.chk_tls), TRUE);
    app.chk_mdns = gtk_check_button_new_with_label("mDNS service discovery");
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(app.chk_mdns), TRUE);
    gtk_box_pack_start(GTK_BOX(opt_box), app.chk_tls, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(opt_box), app.chk_mdns, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(cfg_box), grid, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cfg_box), opt_box, FALSE, FALSE, 0);

    /* Action buttons */
    GtkWidget *act_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    app.btn_start = gtk_button_new_with_label("Start Server");
    GtkStyleContext *bctx1 = gtk_widget_get_style_context(app.btn_start);
    gtk_style_context_add_class(bctx1, "btn-primary");
    app.btn_stop = gtk_button_new_with_label("Stop Server");
    GtkStyleContext *bctx2 = gtk_widget_get_style_context(app.btn_stop);
    gtk_style_context_add_class(bctx2, "btn-danger");
    gtk_widget_set_sensitive(app.btn_stop, FALSE);
    g_signal_connect(app.btn_start, "clicked", G_CALLBACK(on_start), NULL);
    g_signal_connect(app.btn_stop, "clicked", G_CALLBACK(on_stop), NULL);
    gtk_box_pack_start(GTK_BOX(act_box), app.btn_start, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(act_box), app.btn_stop, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(cfg_box), act_box, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(app.config_frame), cfg_box);
    gtk_box_pack_start(GTK_BOX(vbox), app.config_frame, FALSE, FALSE, 0);

    /* -- Connected devices card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("CONNECTED DEVICES"), FALSE, FALSE, 0);
    GtkWidget *dev_card = make_card();
    GtkStyleContext *dc_ctx = gtk_widget_get_style_context(dev_card);
    gtk_style_context_add_class(dc_ctx, "card-tight");

    app.client_store = gtk_list_store_new(3, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    app.client_list = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.client_store));
    g_object_unref(app.client_store);
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(app.client_list), TRUE);

    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    g_object_set(r, "ypad", 10, "xpad", 16, NULL);
    GtkTreeViewColumn *col;

    col = gtk_tree_view_column_new_with_attributes("Device", r, "text", 0, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.client_list), col);

    col = gtk_tree_view_column_new_with_attributes("Session", r, "text", 1, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.client_list), col);

    col = gtk_tree_view_column_new_with_attributes("Status", r, "text", 2, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.client_list), col);

    GtkWidget *scroll_dev = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll_dev), 140);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_dev),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll_dev), app.client_list);
    gtk_container_add(GTK_CONTAINER(dev_card), scroll_dev);
    gtk_box_pack_start(GTK_BOX(vbox), dev_card, FALSE, FALSE, 0);

    /* -- Log card -- */
    gtk_box_pack_start(GTK_BOX(vbox), make_section_label("EVENT LOG"), FALSE, FALSE, 0);
    GtkWidget *log_card = make_card();
    GtkStyleContext *lc_ctx = gtk_widget_get_style_context(log_card);
    gtk_style_context_add_class(lc_ctx, "card-tight");

    app.log_buf = gtk_text_buffer_new(NULL);
    app.log_view = gtk_text_view_new_with_buffer(app.log_buf);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app.log_view), 16);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(app.log_view), 16);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(app.log_view), 12);
    gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(app.log_view), 12);
    GtkStyleContext *lvctx = gtk_widget_get_style_context(app.log_view);
    gtk_style_context_add_class(lvctx, "log-view");

    GtkWidget *scroll_log = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll_log), 160);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll_log),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll_log), app.log_view);
    gtk_container_add(GTK_CONTAINER(log_card), scroll_log);
    gtk_box_pack_start(GTK_BOX(vbox), log_card, TRUE, TRUE, 0);

    g_timeout_add(2000, poll_clients, NULL);
    log_to_gui("NCBP Server ready");

    gtk_widget_show_all(app.window);
    gtk_main();
    return 0;
}
