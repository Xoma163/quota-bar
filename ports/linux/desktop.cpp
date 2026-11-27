#include "desktop.h"
#include <gtk/gtk.h>

namespace desktop {
bool online() { return g_network_monitor_get_network_available(g_network_monitor_get_default()); }
bool russian() { return g_str_has_prefix(g_get_language_names()[0], "ru"); }
bool presentCode(const std::string& code, bool ru, const account::Ready& ready) {
    if (!gtk_init_check(nullptr, nullptr)) return false;
    auto dialog = gtk_message_dialog_new(nullptr, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_NONE, "%s", code.c_str());
    gtk_window_set_title(GTK_WINDOW(dialog), "QuotaBar");
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), ru ?
        "Введите код на странице %s. После подтверждения окно закроется само." :
        "Enter this code at %s. This window closes automatically after confirmation.", account::activeProvider().deviceUrl);
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), ru ? "Копировать код" : "Copy code", 1,
                           ru ? "Отмена" : "Cancel", GTK_RESPONSE_CANCEL, nullptr);
    g_app_info_launch_default_for_uri(account::activeProvider().deviceUrl, nullptr, nullptr);
    int result;
    struct Watch { GtkDialog* dialog; const account::Ready& ready; } watch{GTK_DIALOG(dialog), ready};
    guint timer = g_timeout_add(200, [](gpointer data) -> gboolean {
        auto& watch = *static_cast<Watch*>(data);
        if (watch.ready()) gtk_dialog_response(watch.dialog, GTK_RESPONSE_OK);
        return G_SOURCE_CONTINUE;
    }, &watch);
    while ((result = gtk_dialog_run(GTK_DIALOG(dialog))) == 1)
        gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), code.c_str(), -1);
    g_source_remove(timer);
    gtk_widget_destroy(dialog);
    while (gtk_events_pending()) gtk_main_iteration();
    return result == GTK_RESPONSE_OK;
}
void notify(const std::string& message) {
    const gchar* args[] = {"notify-send", "QuotaBar", message.c_str(), nullptr};
    g_spawn_sync(nullptr, const_cast<gchar**>(args), nullptr, G_SPAWN_SEARCH_PATH,
                 nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
}
}
