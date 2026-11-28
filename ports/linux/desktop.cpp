#include "desktop.h"
#include <gtk/gtk.h>

namespace desktop {
bool online() { return g_network_monitor_get_network_available(g_network_monitor_get_default()); }
bool russian() { return g_str_has_prefix(g_get_language_names()[0], "ru"); }
bool presentCode(const std::string& code,const std::string& url, bool ru, const account::Ready& ready) {
    if (!gtk_init_check(nullptr, nullptr)) return false;
    auto dialog = gtk_message_dialog_new(nullptr, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_NONE, "%s", code.c_str());
    gtk_window_set_title(GTK_WINDOW(dialog), "QuotaBar");
    bool launched = g_app_info_launch_default_for_uri(url.c_str(), nullptr, nullptr);
    gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dialog), "%s", launched ? (ru ?
        "Введите код на странице ниже. После подтверждения окно закроется само." :
        "Enter this code at the address below. This window closes automatically after confirmation.") : (ru ?
        "Не удалось открыть браузер. Скопируйте адрес ниже, откройте его в браузере и введите код." :
        "Could not open the browser. Copy the address below, open it in your browser, and enter the code."));
    auto link = gtk_label_new(url.c_str());
    gtk_label_set_selectable(GTK_LABEL(link), TRUE);
    gtk_box_pack_start(GTK_BOX(gtk_message_dialog_get_message_area(GTK_MESSAGE_DIALOG(dialog))), link, FALSE, FALSE, 0);
    gtk_widget_show(link);
    gtk_dialog_add_buttons(GTK_DIALOG(dialog), ru ? "Копировать код" : "Copy code", 1,
                           ru ? "Копировать ссылку" : "Copy link", 2,
                           ru ? "Отмена" : "Cancel", GTK_RESPONSE_CANCEL, nullptr);
    int result;
    struct Watch { GtkDialog* dialog; const account::Ready& ready; } watch{GTK_DIALOG(dialog), ready};
    guint timer = g_timeout_add(200, [](gpointer data) -> gboolean {
        auto& watch = *static_cast<Watch*>(data);
        if (watch.ready()) gtk_dialog_response(watch.dialog, GTK_RESPONSE_OK);
        return G_SOURCE_CONTINUE;
    }, &watch);
    while ((result = gtk_dialog_run(GTK_DIALOG(dialog))) == 1 || result == 2) {
        if (auto clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD))
            gtk_clipboard_set_text(clipboard, result == 1 ? code.c_str() : url.c_str(), -1);
    }
    g_source_remove(timer);
    gtk_widget_destroy(dialog);
    while (gtk_events_pending()) gtk_main_iteration();
    return result == GTK_RESPONSE_OK;
}
bool notify(const std::string& message) {
    const gchar* args[] = {"notify-send", "--", "QuotaBar", message.c_str(), nullptr};
    auto flags = static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL);
    gint status = 0;
    return g_spawn_sync(nullptr, const_cast<gchar**>(args), nullptr, flags,
                        nullptr, nullptr, nullptr, nullptr, &status, nullptr) &&
           g_spawn_check_wait_status(status, nullptr);
}
}
