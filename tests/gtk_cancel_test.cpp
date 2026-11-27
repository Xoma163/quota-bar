// Exercise the real dialog and click its default button on an isolated X server.
#include "../ports/linux/preferences.cpp"
int main(int argc,char** argv) {
    gtk_init(&argc,&argv);
    for(bool ru:{false,true}) {
        Window ui;
        ui.window=gtk_window_new(GTK_WINDOW_TOPLEVEL);
        ui.russian=ru; ui.executable="/bin/false";
        g_idle_add([](gpointer)->gboolean {
            GList* windows=gtk_window_list_toplevels(); bool clicked=false;
            for(auto p=windows;p;p=p->next) if(GTK_IS_MESSAGE_DIALOG(p->data)) {
                auto button=gtk_window_get_default_widget(GTK_WINDOW(p->data));
                if(!button || gtk_dialog_get_response_for_widget(GTK_DIALOG(p->data),button)!=GTK_RESPONSE_NO) std::abort();
                gtk_button_clicked(GTK_BUTTON(button)); clicked=true; break;
            }
            g_list_free(windows); if(!clicked) std::abort(); return G_SOURCE_REMOVE;
        },nullptr);
        invoke(&ui,"uninstall");
        if(ui.busy || !ui.window) return 1;
        gtk_widget_destroy(ui.window);
    }
}
