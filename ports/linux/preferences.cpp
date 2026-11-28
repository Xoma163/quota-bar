#include "json.h"
#include "../../src/global_proxy.h"
#include <gtk/gtk.h>
#include <filesystem>
#include <map>

namespace {
struct Window {
    GtkWidget *window{}, *body{};
    std::string executable = std::filesystem::read_symlink("/proc/self/exe").string();
    bool busy{}, russian{};
    bool modelBusy{}, proxyEdited{};
    std::map<std::string,std::map<std::string,std::string>> drafts;
    GtkEntryBuffer* proxyDraft=gtk_entry_buffer_new(nullptr,0);
    ~Window() { g_object_unref(proxyDraft); }
    guint retry{};
};
using V = picojson::value;
const std::string& string(const V& o,const char* k) { return o.get(k).get<std::string>(); }
void invoke(Window*,const char*);
void notice(Window*,const std::string&);

bool saveProxy(Window* ui) {
    if(!gtk_entry_buffer_get_length(ui->proxyDraft)) {
        auto d=gtk_message_dialog_new(GTK_WINDOW(ui->window),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_NONE,"%s",
            ui->russian?"Удалить сохранённый прокси?":"Clear the saved proxy?");
        gtk_dialog_add_buttons(GTK_DIALOG(d),ui->russian?"Отмена":"Cancel",GTK_RESPONSE_CANCEL,
            ui->russian?"Удалить":"Clear",GTK_RESPONSE_ACCEPT,nullptr);
        gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_CANCEL);
        int answer=gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
        if(answer!=GTK_RESPONSE_ACCEPT || !ui->window || ui->busy || ui->modelBusy) return false;
    }
    try {
        proxysettings::save(gtk_entry_buffer_get_text(ui->proxyDraft));
        gtk_entry_buffer_set_text(ui->proxyDraft,"",0);
        ui->proxyEdited=false;
        return true;
    } catch(...) {
        notice(ui,ui->russian?"Не удалось сохранить настройки прокси.":"Could not save proxy settings.");
        return false;
    }
}

void click(GtkWidget* widget, gpointer data) {
    auto id=static_cast<const char*>(g_object_get_data(G_OBJECT(widget),"field"));
    if(id) {
        auto tab=static_cast<const char*>(g_object_get_data(G_OBJECT(widget),"tab"));
        auto base=static_cast<const char*>(g_object_get_data(G_OBJECT(widget),"base"));
        std::string command;
        if(GTK_IS_COMBO_BOX(widget)) {
            auto value=gtk_combo_box_get_active_id(GTK_COMBO_BOX(widget));
            if(!value || !*value) return;
            command=value;
        } else command=std::string(id)+(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget))?"=1":"=0");
        auto& draft=static_cast<Window*>(data)->drafts[tab];
        if(command==base) draft.erase(id); else draft[id]=command;
        return;
    }
    const char* cmd=GTK_IS_COMBO_BOX(widget)?gtk_combo_box_get_active_id(GTK_COMBO_BOX(widget)):
        static_cast<const char*>(g_object_get_data(G_OBJECT(widget),"command"));
    if(cmd && *cmd) invoke(static_cast<Window*>(data),cmd);
}
void render(Window* ui,const V& model) {
    ui->russian=model.get("russian").get<bool>();
    ui->modelBusy=model.get("busy")==V(true);
    auto settings=gtk_settings_get_default();
    auto theme=string(model,"THEME");
    if(theme=="system") {
        gtk_settings_reset_property(settings,"gtk-theme-name");
        gtk_settings_reset_property(settings,"gtk-application-prefer-dark-theme");
    } else g_object_set(settings,"gtk-theme-name","Adwaita","gtk-application-prefer-dark-theme",theme=="dark",nullptr);
    gtk_window_set_title(GTK_WINDOW(ui->window),string(model,"title").c_str());
    int selected=ui->body ? gtk_notebook_get_current_page(GTK_NOTEBOOK(ui->body)) : 0;
    if(ui->body) gtk_widget_destroy(ui->body);
    ui->body=gtk_notebook_new();
    gtk_container_set_border_width(GTK_CONTAINER(ui->body),8);
    gtk_container_add(GTK_CONTAINER(ui->window),ui->body);
    GtkWidget *section=nullptr,*row=nullptr;
    int previous=-1;
    std::map<std::string,GtkWidget*> pages;
    for(const auto& tab:model.get("tabs").get<picojson::array>()) {
        auto page=gtk_box_new(GTK_ORIENTATION_VERTICAL,5); pages[string(tab,"id")]=page;
        gtk_notebook_append_page(GTK_NOTEBOOK(ui->body),page,gtk_label_new(string(tab,"label").c_str()));
    }
    for(const auto& f:model.get("fields").get<picojson::array>()) {
        auto kind=string(f,"kind"); const char* caption=string(f,"label").c_str();
        if(kind=="group") {
            auto frame=gtk_frame_new(caption); gtk_box_pack_start(GTK_BOX(pages.at(string(f,"tab"))),frame,FALSE,FALSE,0);
            section=gtk_box_new(GTK_ORIENTATION_VERTICAL,3); gtk_container_set_border_width(GTK_CONTAINER(section),5);
            gtk_container_add(GTK_CONTAINER(frame),section); previous=-1; continue;
        }
        if(kind=="footer") {
            auto button=gtk_button_new_with_label(caption);
            gtk_widget_set_halign(button,GTK_ALIGN_END);
            gtk_box_pack_end(GTK_BOX(pages.at(string(f,"tab"))),button,FALSE,FALSE,4);
            g_object_set_data(G_OBJECT(button),"command",(gpointer)(string(f,"id")=="CODEX_APPLY"?"apply-codex":"apply-general"));
            g_signal_connect(button,"clicked",G_CALLBACK(click),ui);
            gtk_widget_set_sensitive(button,!ui->modelBusy);
            continue;
        }
        int index=static_cast<int>(f.get("row").get<double>());
        if(index!=previous) { row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,5); gtk_box_pack_start(GTK_BOX(section),row,FALSE,FALSE,0); previous=index; }
        GtkWidget* item=nullptr;
        const auto& id=string(f,"id"); bool enabled=f.get("enabled").get<bool>();
        const auto& tab=string(f,"tab"); auto& draft=ui->drafts[tab];
        auto base=string(f,"value");
        if(kind=="toggle") base=id+"="+base;
        if(draft.count(id) && draft.at(id)==base) draft.erase(id);
        const auto& value=draft.count(id)?draft.at(id):base;
        if(kind=="choice") {
            auto label=gtk_label_new(caption); gtk_label_set_xalign(GTK_LABEL(label),0); gtk_widget_set_size_request(label,160,-1);
            gtk_box_pack_start(GTK_BOX(row),label,FALSE,FALSE,0);
            item=gtk_combo_box_text_new(); auto combo=GTK_COMBO_BOX_TEXT(item);
            for(const auto& opt:f.get("options").get<picojson::array>())
                gtk_combo_box_text_append(combo,string(opt,"command").c_str(),string(opt,"text").c_str());
            gtk_combo_box_set_active_id(GTK_COMBO_BOX(item),value.c_str());
        } else if(id=="PROXY_URL" && kind=="secret") {
            auto label=gtk_label_new(caption); gtk_box_pack_start(GTK_BOX(row),label,FALSE,FALSE,0);
            item=gtk_entry_new(); auto entry=GTK_ENTRY(item);
            gtk_entry_set_input_purpose(entry,GTK_INPUT_PURPOSE_URL);
            g_object_set(settings,"gtk-entry-password-hint-timeout",0,nullptr);
            gtk_entry_set_buffer(entry,ui->proxyDraft);
            g_signal_connect(entry,"changed",G_CALLBACK(+[](GtkEditable*,Window* ui){ui->proxyEdited=true;}),ui);
            gtk_entry_set_placeholder_text(entry,ui->russian?"Новый URL прокси":"New proxy URL");
        } else if(kind=="value") {
            item=gtk_label_new(caption); gtk_label_set_xalign(GTK_LABEL(item),0); gtk_label_set_ellipsize(GTK_LABEL(item),PANGO_ELLIPSIZE_END);
        } else {
            item=kind=="toggle"?gtk_check_button_new_with_label(caption):gtk_button_new_with_label(caption);
            if(id=="UNINSTALL") gtk_style_context_add_class(gtk_widget_get_style_context(item),GTK_STYLE_CLASS_DESTRUCTIVE_ACTION);
            if(kind=="toggle") gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(item),value==id+"=1");
            if(kind!="toggle") {
                g_object_set_data_full(G_OBJECT(item),"command",g_strdup(string(f,"command").c_str()),g_free);
                g_signal_connect(item,"clicked",G_CALLBACK(click),ui);
            }
        }
        if(kind=="choice" || kind=="toggle") {
            g_object_set_data_full(G_OBJECT(item),"tab",g_strdup(tab.c_str()),g_free);
            g_object_set_data_full(G_OBJECT(item),"field",g_strdup(id.c_str()),g_free);
            g_object_set_data_full(G_OBJECT(item),"base",g_strdup(base.c_str()),g_free);
            g_signal_connect(item,kind=="toggle"?"toggled":"changed",G_CALLBACK(click),ui);
        }
        gtk_widget_set_sensitive(item,enabled);
        gtk_box_pack_start(GTK_BOX(row),item,TRUE,TRUE,0);
    }
    gtk_widget_show_all(ui->window);
    gtk_notebook_set_current_page(GTK_NOTEBOOK(ui->body),selected);
}
void notice(Window* ui,const std::string& text) {
    auto d=gtk_message_dialog_new(GTK_WINDOW(ui->window),GTK_DIALOG_MODAL,GTK_MESSAGE_INFO,GTK_BUTTONS_CLOSE,"%s",text.c_str());
    gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
}
void invoke(Window* ui,const char* cmd) {
    if(!ui->window || ui->busy) return;
    std::string batch;
    bool general=std::string_view(cmd)=="apply-general", codex=std::string_view(cmd)=="apply-codex";
    if(general || codex) {
        if(ui->modelBusy) return;
        if(general && ui->proxyEdited && !saveProxy(ui)) return;
        for(const auto& entry:ui->drafts[general?"general":"openai-codex"]) {
            if(!batch.empty()) batch+=';';
            batch+=entry.second;
        }
        if(batch.empty()) return;
        batch.insert(0,general?"page-general=":"page-codex="); cmd=batch.c_str();
    }
    if(std::string_view(cmd)=="github") {
        const char* url="https://github.com/Xoma163/quota-bar";
        if(!g_app_info_launch_default_for_uri(url,nullptr,nullptr))
            notice(ui,std::string(ui->russian?"Не удалось открыть браузер. Откройте этот адрес вручную:\n":
                "Could not open the browser. Open this address manually:\n")+url);
        return;
    }
    if(ui->retry) {g_source_remove(ui->retry); ui->retry=0;}
    if(std::string_view(cmd)=="uninstall") {
        bool ru=ui->russian;
        auto d=gtk_message_dialog_new(GTK_WINDOW(ui->window),GTK_DIALOG_MODAL,GTK_MESSAGE_WARNING,GTK_BUTTONS_NONE,"%s",
            ru?"Удалить QuotaBar для текущего пользователя?":"Uninstall QuotaBar for the current user?");
        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),"%s",ru?
            "Будут удалены:\n— запись QuotaBar в Secret Service;\n— настройки, кэш и журнал;\n— активная управляемая копия и её ссылки GNOME/KDE.\n\nСистемный пакет и резервные копии останутся. Это действие нельзя отменить.":
            "This will remove:\n— the QuotaBar entry in Secret Service;\n— settings, cache and log;\n— the active managed copy and its GNOME/KDE links.\n\nSystem packages and backup versions will remain. This action cannot be undone.");
        gtk_dialog_add_buttons(GTK_DIALOG(d),ru?"Нет":"No",GTK_RESPONSE_NO,ru?"Да":"Yes",GTK_RESPONSE_YES,nullptr);
        gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_NO);
        int answer=gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
        if(answer!=GTK_RESPONSE_YES || !ui->window) return;
        cmd="uninstall-confirmed";
    }
    auto child=g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE,nullptr,ui->executable.c_str(),cmd,"--form",nullptr);
    if(!child) {notice(ui,"QuotaBar: helper unavailable");return;}
    ui->busy=true;
    if(ui->body) gtk_widget_set_sensitive(ui->body,FALSE);
    g_subprocess_communicate_utf8_async(child,nullptr,nullptr,[](GObject* obj,GAsyncResult* res,gpointer ptr){
        auto ui=static_cast<Window*>(g_object_get_data(G_OBJECT(ptr),"preferences")); gchar* output=nullptr;
        bool ok=g_subprocess_communicate_utf8_finish(G_SUBPROCESS(obj),res,&output,nullptr,nullptr);
        if(!ui->window) {g_free(output); g_object_unref(ptr); return;}
        ui->busy=false;
        try {
            if(!ok || !output) throw std::runtime_error("helper unavailable");
            auto model=json::parse(output);
            if(g_subprocess_get_successful(G_SUBPROCESS(obj)) && model.get("uninstalled")==V(true) &&
               model.get("busy")!=V(true)) {
                gtk_widget_destroy(ui->window); g_free(output); g_object_unref(ptr); return;
            }
            render(ui,model);
            if(model.get("busy").get<bool>()) {
                ui->retry=g_timeout_add(1000,[](gpointer data)->gboolean {
                    auto ui=static_cast<Window*>(data); ui->retry=0;
                    invoke(ui,"peek"); return G_SOURCE_REMOVE;
                },ui);
                g_free(output); g_object_unref(ptr); return;
            }
            bool offered=false;
            if(model.contains("latestBuild") && model.get("latestBuild").get<double>()>model.get("currentBuild").get<double>()) {
                namespace fs=std::filesystem;
                auto current=fs::path(g_get_user_data_dir())/"quotabar/current";
                std::error_code ec;
                auto script=current/"share/quotabar/update-user.sh";
                if(fs::is_symlink(current) && fs::equivalent(current/"bin/codex-quota-bar",ui->executable,ec) &&
                   fs::exists(script) && fs::exists(script.parent_path()/"update.pub")) {
                    offered=true; bool ru=model.get("russian").get<bool>();
                    auto d=gtk_message_dialog_new(GTK_WINDOW(ui->window),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_YES_NO,"%s",
                        ru?"Скачать и установить обновление QuotaBar?":"Download and install the QuotaBar update?");
                    int answer=gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
                     if(ui->window && answer==GTK_RESPONSE_YES) {
                        auto build=std::to_string(static_cast<int>(model.get("latestBuild").get<double>()));
                        auto job=g_subprocess_new(G_SUBPROCESS_FLAGS_NONE,nullptr,script.c_str(),build.c_str(),nullptr);
                        if(!job) throw std::runtime_error("updater unavailable");
                        // Keep the settings process alive until the transaction finishes.
                        auto app=G_APPLICATION(gtk_window_get_application(GTK_WINDOW(ui->window))); g_application_hold(app);
                        struct Completion { GtkWidget* owner; bool ru; GApplication* app; };
                        ui->busy=true; gtk_widget_set_sensitive(ui->body,FALSE);
                        g_subprocess_wait_check_async(job,nullptr,[](GObject* j,GAsyncResult* r,gpointer p){
                            auto c=static_cast<Completion*>(p); bool ok=g_subprocess_wait_check_finish(G_SUBPROCESS(j),r,nullptr);
                            auto ui=static_cast<Window*>(g_object_get_data(G_OBJECT(c->owner),"preferences"));
                            if(ui->window) {
                                gtk_widget_set_sensitive(ui->body,TRUE);
                                 notice(ui,ok?(c->ru?"Обновлено. Войдите в сеанс заново для обновления панели.":"Updated. Sign in to your desktop again to reload the panel."):
                                     (c->ru?"Обновление не установлено.":"Update was not installed."));
                                 if(ok && ui->window) gtk_widget_destroy(ui->window);
                            }
                            ui->busy=false; g_object_unref(c->owner); g_application_release(c->app); delete c;
                        },new Completion{GTK_WIDGET(g_object_ref(ui->window)),ru,app}); g_object_unref(job);
                    }
                } else {
                    offered=true;
                    notice(ui,string(model,"notice") + (ui->russian ? "\nУстановка из виджета недоступна. Обновите системный пакет через пакетный менеджер либо установите подписанную пользовательскую сборку." : "\nIn-app installation is unavailable. Update your system package with its package manager or install a signed per-user build."));
                }
            }
            if(!offered && model.contains("notice")) notice(ui,string(model,"notice"));
        } catch(const std::exception&) {if(ui->body) gtk_widget_set_sensitive(ui->body,TRUE); notice(ui,"QuotaBar: could not load settings");}
        g_free(output); g_object_unref(ptr);
    },g_object_ref(ui->window));
    g_object_unref(child);
}
}

int linuxPreferences() {
    auto app=gtk_application_new("org.codexquotabar.Preferences",G_APPLICATION_FLAGS_NONE);
    g_signal_connect(app,"activate",G_CALLBACK(+[](GtkApplication* app,gpointer){
        auto window=GTK_WIDGET(g_object_get_data(G_OBJECT(app),"preferences-window"));
        if(!window) {
            auto ui=new Window;
            ui->window=gtk_application_window_new(app); gtk_window_set_default_size(GTK_WINDOW(ui->window),460,-1);
            window=ui->window;
            g_object_set_data(G_OBJECT(app),"preferences-window",window);
            g_object_set_data_full(G_OBJECT(window),"preferences",ui,[](gpointer p){delete static_cast<Window*>(p);});
            g_signal_connect(window,"destroy",G_CALLBACK(+[](GtkWidget* widget,gpointer p){
                auto ui=static_cast<Window*>(g_object_get_data(G_OBJECT(widget),"preferences"));
                if(ui->retry) {g_source_remove(ui->retry); ui->retry=0;}
                ui->window=ui->body=nullptr;
                g_object_set_data(G_OBJECT(p),"preferences-window",nullptr);
            }),app);
            gtk_window_set_title(GTK_WINDOW(ui->window),"QuotaBar");
            gtk_widget_show(window); gtk_window_present(GTK_WINDOW(window)); invoke(ui,"peek");
        } else {
            gtk_window_present(GTK_WINDOW(window));
        }
    }),nullptr);
    int status=g_application_run(G_APPLICATION(app),0,nullptr);g_object_unref(app);return status;
}
