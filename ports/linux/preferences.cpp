#include "json.h"
#include <gtk/gtk.h>
#include <filesystem>
#include <map>

namespace {
struct Window {
    GtkWidget *window{}, *body{};
    std::string executable = std::filesystem::read_symlink("/proc/self/exe").string();
    bool busy{}, russian{};
    bool routeReady{}, signedIn{}, modelBusy{};
    std::string routeMode="official", routeAddress;
    GtkWidget *address{}, *test{};
    guint retry{};
};
using V = picojson::value;
const std::string& string(const V& o,const char* k) { return o.get(k).get<std::string>(); }
void invoke(Window*,const char*);

void click(GtkWidget* widget, gpointer data) {
    const char* cmd=GTK_IS_COMBO_BOX(widget)?gtk_combo_box_get_active_id(GTK_COMBO_BOX(widget)):
        static_cast<const char*>(g_object_get_data(G_OBJECT(widget),"command"));
    if(cmd && *cmd) invoke(static_cast<Window*>(data),cmd);
}
void render(Window* ui,const V& model) {
    ui->russian=model.get("russian").get<bool>();
    ui->signedIn=model.get("signedIn")!=V(false);
    ui->modelBusy=model.get("busy")==V(true);
    if(!ui->routeReady && model.get("routeMode").is<std::string>() && model.get("routeAddress").is<std::string>()) {
        const auto& mode=string(model,"routeMode");
        ui->routeMode=mode=="api-openai"?mode:(mode=="api" || mode=="proxy"?"api":"official");
        ui->routeAddress=mode=="proxy"?"":string(model,"routeAddress"); ui->routeReady=true;
    }
    auto settings=gtk_settings_get_default();
    auto theme=string(model,"THEME");
    if(theme=="system") {
        gtk_settings_reset_property(settings,"gtk-theme-name");
        gtk_settings_reset_property(settings,"gtk-application-prefer-dark-theme");
    } else g_object_set(settings,"gtk-theme-name","Adwaita","gtk-application-prefer-dark-theme",theme=="dark",nullptr);
    gtk_window_set_title(GTK_WINDOW(ui->window),string(model,"title").c_str());
    int selected=ui->body ? gtk_notebook_get_current_page(GTK_NOTEBOOK(ui->body)) : 0;
    if(ui->body) gtk_widget_destroy(ui->body);
    ui->address=ui->test=nullptr;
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
        if(string(f,"id")=="ROUTE_TYPE") continue;
        int index=static_cast<int>(f.get("row").get<double>());
        if(index!=previous) { row=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,5); gtk_box_pack_start(GTK_BOX(section),row,FALSE,FALSE,0); previous=index; }
        GtkWidget* item=nullptr;
        const auto& id=string(f,"id"); bool enabled=f.get("enabled").get<bool>();
        if(kind=="choice" || (id=="ROUTE_ADDRESS" && kind=="edit")) {
            auto label=gtk_label_new(caption); gtk_label_set_xalign(GTK_LABEL(label),0); gtk_widget_set_size_request(label,160,-1);
            gtk_box_pack_start(GTK_BOX(row),label,FALSE,FALSE,0);
            if(id=="ROUTE_ADDRESS") {
                gtk_orientable_set_orientation(GTK_ORIENTABLE(row),GTK_ORIENTATION_VERTICAL);
                ui->address=item=gtk_scrolled_window_new(nullptr,nullptr);
                gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(item),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
                gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(item),GTK_SHADOW_IN);
                auto editor=GTK_TEXT_VIEW(gtk_text_view_new());
                gtk_text_view_set_wrap_mode(editor,GTK_WRAP_CHAR); gtk_text_view_set_accepts_tab(editor,FALSE);
                auto layout=gtk_widget_create_pango_layout(GTK_WIDGET(editor),"Mg\nMg"); int height=0;
                pango_layout_get_pixel_size(layout,nullptr,&height); g_object_unref(layout);
                gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(item),height+6);
                gtk_container_add(GTK_CONTAINER(item),GTK_WIDGET(editor));
                auto buffer=gtk_text_view_get_buffer(editor); gtk_text_buffer_set_text(buffer,ui->routeAddress.c_str(),-1);
                g_signal_connect(buffer,"changed",G_CALLBACK(+[](GtkTextBuffer* b,Window* ui){
                    GtkTextIter start; GtkTextIter end; gtk_text_buffer_get_bounds(b,&start,&end);
                    auto text=gtk_text_buffer_get_text(b,&start,&end,FALSE); ui->routeAddress=text; g_free(text);
                }),ui);
            } else {
                item=gtk_combo_box_text_new(); auto combo=GTK_COMBO_BOX_TEXT(item);
                if(id=="SERVER") {
                    gtk_combo_box_text_append(combo,"official",ui->russian?"Официальный":"Official");
                    gtk_combo_box_text_append(combo,"api",ui->russian?"Свой API: вход через API":"Custom API: API login");
                    gtk_combo_box_text_append(combo,"api-openai",ui->russian?"Свой API: вход через OpenAI":"Custom API: OpenAI login");
                    gtk_combo_box_set_active_id(GTK_COMBO_BOX(item),ui->routeMode.c_str());
                    g_signal_connect(item,"changed",G_CALLBACK(+[](GtkComboBox* box,Window* ui){
                        auto value=gtk_combo_box_get_active_id(box); if(!value) return;
                        ui->routeMode=value;
                        auto enabled=ui->routeMode!="official" && !ui->modelBusy;
                        if(ui->address) gtk_widget_set_sensitive(ui->address,enabled);
                        if(ui->test) gtk_widget_set_sensitive(ui->test,enabled);
                    }),ui);
                } else {
                    for(const auto& opt:f.get("options").get<picojson::array>())
                        gtk_combo_box_text_append(combo,string(opt,"command").c_str(),string(opt,"text").c_str());
                    gtk_combo_box_set_active_id(GTK_COMBO_BOX(item),string(f,"value").c_str());
                    g_signal_connect(item,"changed",G_CALLBACK(click),ui);
                }
            }
        } else if(kind=="value") {
            item=gtk_label_new(caption); gtk_label_set_xalign(GTK_LABEL(item),0); gtk_label_set_ellipsize(GTK_LABEL(item),PANGO_ELLIPSIZE_END);
        } else {
            item=kind=="toggle"?gtk_check_button_new_with_label(caption):gtk_button_new_with_label(caption);
            if(id=="UNINSTALL") gtk_style_context_add_class(gtk_widget_get_style_context(item),GTK_STYLE_CLASS_DESTRUCTIVE_ACTION);
            if(kind=="toggle") gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(item),string(f,"value")=="1");
            if(id=="ROUTE_TEST") ui->test=item;
            g_object_set_data_full(G_OBJECT(item),"command",g_strdup(id=="ROUTE_TEST"?"route-test":id=="ROUTE_SAVE"?"route-save":string(f,"command").c_str()),g_free);
            g_signal_connect(item,"clicked",G_CALLBACK(click),ui);
        }
        if(id=="ROUTE_ADDRESS" || id=="ROUTE_TEST") enabled=ui->routeMode!="official" && !ui->modelBusy;
        if(id=="ROUTE_SAVE") enabled=!ui->modelBusy;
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
    std::string routeCommand;
    if(std::string_view(cmd)=="route-test" || std::string_view(cmd)=="route-save") {
        bool save=std::string_view(cmd)=="route-save", ru=ui->russian;
        bool custom=ui->routeMode!="official";
        if(ui->modelBusy || (!save && !custom)) return;
        if(save && ui->signedIn) {
            notice(ui,ru?"Сначала выйдите из аккаунта, чтобы изменить сервер.":"Sign out before changing the server."); return;
        }
        if(custom && ui->routeAddress.find_first_of("@?#|\r\n")!=std::string::npos) {
            notice(ui,ru?"Укажите адрес без учётных данных, параметров или фрагмента.":"Enter an address without credentials, query parameters, or fragments."); return;
        }
        if(save && custom) {
            const char* warning=ui->routeMode=="api-openai" ? (ru?
                "На указанный адрес будет отправлен токен доступа OpenAI, но не токен обновления.":
                "This URL will receive your OpenAI access token, but not your refresh token.") : (ru?
                "На указанный адрес будут отправлены данные авторизации.":
                "This URL will receive your authentication credentials.");
            auto d=gtk_message_dialog_new(GTK_WINDOW(ui->window),GTK_DIALOG_MODAL,GTK_MESSAGE_WARNING,GTK_BUTTONS_NONE,"%s",warning);
            gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(d),"%s",ui->routeAddress.c_str());
            gtk_dialog_add_buttons(GTK_DIALOG(d),ru?"Отмена":"Cancel",GTK_RESPONSE_CANCEL,ru?"Доверять и применить":"Trust and apply",GTK_RESPONSE_ACCEPT,nullptr);
            gtk_dialog_set_default_response(GTK_DIALOG(d),GTK_RESPONSE_CANCEL);
            int answer=gtk_dialog_run(GTK_DIALOG(d)); gtk_widget_destroy(d);
            if(answer!=GTK_RESPONSE_ACCEPT || !ui->window) return;
        }
        routeCommand=std::string(cmd)+"="+ui->routeMode+"|"+(custom?ui->routeAddress:"");
        cmd=routeCommand.c_str();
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
