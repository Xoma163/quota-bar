import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import St from 'gi://St';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';

export default class QuotaBar extends Extension {
    enable() {
        const ru = GLib.get_language_names()[0].startsWith('ru');
        this.russian = ru;
        this.button = new PanelMenu.Button(0, 'QuotaBar');
        this.label = new St.Label({text: 'Quota: —', y_align: 2});
        const row = new St.BoxLayout({style_class: 'panel-status-menu-box'});
        const icon = new St.Icon({gicon: new Gio.FileIcon({file: this.dir.get_child('quotabar.svg')}), icon_size: 16});
        row.add_child(icon);
        row.add_child(this.label);
        this.button.add_child(row);
        this.account = this.button.menu.addAction('QuotaBar', () => {});
        this.account.setSensitive(false);
        this.info = this.button.menu.addAction('QuotaBar', () => {});
        this.info.setSensitive(false);
        this.translations = [];
        const action = (r, e, command) => {
            const item = this.button.menu.addAction(ru ? r : e, typeof command === 'function' ? command : () => this.run(command));
            this.translations.push([item, r, e]);
            return item;
        };
        action('Обновить сейчас', 'Refresh now', 'refresh');
        this.heading = new PopupMenu.PopupSeparatorMenuItem();
        this.button.menu.addMenuItem(this.heading);
        this.credits = new PopupMenu.PopupSubMenuMenuItem('');
        this.button.menu.addMenuItem(this.credits);
        this.usage = action('Открыть Usage', 'Open Usage', () =>
            this.usageUrl && Gio.AppInfo.launch_default_for_uri(this.usageUrl, null));
        action('Настройки…', 'Settings…', () => {
            try { Gio.Subprocess.new(['codex-quota-bar','settings'], Gio.SubprocessFlags.NONE); }
            catch { this.helperFailed(); }
        });
        for(const item of [this.heading,this.credits,this.usage]) item.visible=false;
        this.icon = icon;
        Main.panel.addToStatusArea(this.uuid, this.button);
        this.tip = new St.Label({style_class: 'dash-label', visible: false, reactive: false});
        Main.layoutManager.addTopChrome(this.tip);
        this.button.track_hover = true;
        this.button.connect('notify::hover', () => {
            if (this.hoverTimer) { GLib.Source.remove(this.hoverTimer); this.hoverTimer = 0; }
            this.tip.hide();
            if (!this.button.hover) return;
            this.hoverTimer = GLib.timeout_add(GLib.PRIORITY_DEFAULT, 500, () => {
                this.hoverTimer = 0;
                if (this.tip.text && !this.button.menu.isOpen) {
                    this.tip.show();
                    const [x,y] = this.button.get_transformed_position();
                    const m = Main.layoutManager.findMonitorForActor(this.button);
                    this.tip.set_position(Math.max(m.x,Math.min(x,m.x+m.width-this.tip.width)),
                        Math.min(y+this.button.height+4,m.y+m.height-this.tip.height));
                }
                return GLib.SOURCE_REMOVE;
            });
        });
        this.button.menu.connect('open-state-changed', () => this.tip.hide());
        this.network = Gio.NetworkMonitor.get_default();
        this.networkSignal = this.network.connect('network-changed', (_monitor, available) => {
            if (available) this.run('panel-status');
        });
        this.run('panel-status');
        this.timer = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 30, () => {
            this.run('panel-status'); return GLib.SOURCE_CONTINUE;
        });
    }
    run(command) {
        if (this.child) return;
        try {
            const child = Gio.Subprocess.new(['codex-quota-bar', command], Gio.SubprocessFlags.STDOUT_PIPE);
            this.child = child;
            child.communicate_utf8_async(null, null, (proc, result) => {
                if (this.child !== proc) return;
                this.child = null;
                try {
                    const [, output] = proc.communicate_utf8_finish(result);
                    if (!proc.get_successful()) { this.helperFailed(); return; }
                    const state = JSON.parse(output);
                    if (!state || !['label','tooltip','status','accountLabel','providerHeading','usageUrl'].every(k => typeof state[k] === 'string') ||
                        !['stale','russian','icon','signedIn'].every(k => typeof state[k] === 'boolean') || !Number.isInteger(state.credits)) {
                        this.helperFailed(); return;
                    }
                    this.russian = state.russian;
                    this.usageUrl = state.usageUrl;
                    this.label.text = state.label;
                    this.tip.text = state.tooltip;
                    this.label.opacity = state.stale ? 130 : 255;
                    this.info.label.text = state.status;
                    for (const [item, russian, english] of this.translations)
                        item.label.text = state.russian ? russian : english;
                    this.icon.visible = state.icon;
                    this.account.label.text = state.accountLabel;
                    this.heading.label.text=state.providerHeading;
                    this.heading.visible=this.usage.visible=state.signedIn;
                    this.credits.visible=state.credits>=0;
                    this.credits.label.text=(state.russian?'Доступно сбросов: ':'Available resets: ')+state.credits;
                    this.credits.menu.removeAll();
                    const details=Array.isArray(state.creditDetails) ? state.creditDetails : [];
                    for(const detail of details)
                        if(typeof detail==='string') this.credits.menu.addMenuItem(new PopupMenu.PopupMenuItem(detail,{reactive:false,can_focus:false}));
                    this.credits.setSensitive(details.length>0);
                } catch { this.helperFailed(); }
            });
        } catch { this.helperFailed(); }
    }
    helperFailed() {
        this.label.opacity = 130;
        const message = this.russian ? 'QuotaBar: служебная программа недоступна' : 'QuotaBar: helper unavailable';
        this.info.label.text = message;
        this.tip.text = message;
    }
    disable() {
        if (this.hoverTimer) GLib.Source.remove(this.hoverTimer);
        this.hoverTimer = 0;
        this.network.disconnect(this.networkSignal);
        GLib.Source.remove(this.timer);
        this.child?.force_exit();
        this.child = null;
        this.button.destroy();
        this.tip.destroy();
    }
}
