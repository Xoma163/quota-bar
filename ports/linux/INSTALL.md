# Linux installation

English · [Русский](INSTALL.ru.md)

## Per-user install with signed updates

Start with a trusted release archive containing `share/quotabar/update.pub`. From the extracted directory, as your normal user, run the following for a fresh installation. Do not overwrite an existing managed installation. Make sure `~/.local/bin` is in the desktop session's PATH and takes precedence over any old system helper.

```sh
set -e
data=${XDG_DATA_HOME:-$HOME/.local/share}
root=$data/quotabar
mkdir -p "$root" "$HOME/.local/bin"
mkdir "$root/initial"
cp -a bin share "$root/initial/"
ln -sT "$root/initial" "$root/current"
ln -sT "$root/current/bin/codex-quota-bar" "$HOME/.local/bin/codex-quota-bar"
```

Link your panel integration instead of copying it. For GNOME, create `~/.local/share/gnome-shell/extensions` (use `$data` for a custom XDG data home) and link `$root/current/share/gnome` there as `quota-bar@codexquotabar.local`. For Plasma, link `$root/current/share/plasma` in `$data/plasma/plasmoids` as `org.codexquotabar.panel`. Remove an old copied widget first. Re-enter the session and enable the widget. All linked files then follow the same selected release.

**General → Check for updates** offers installation after a newer release is found. The updater requires `curl`, `openssl`, `flock`, `tar` and GNU coreutils. It verifies the signed SHA-256 manifest and switches `current` only after extraction succeeds. A desktop session restart may be needed. Old versions remain under `$root` for manual rollback. No sudo is used. System packages and unmanaged installations must be updated externally.

## Manual system install

The release binary targets Ubuntu 24.04 or a compatible distribution. Install runtime libraries for GTK 3, libcurl and libsecret. A running Secret Service provider is required for sign-in. Install `libnotify-bin` for notifications. No Python runtime is needed.

Extract the archive, open its directory, and install the executable:

```sh
sudo install -m 755 bin/codex-quota-bar /usr/local/bin/codex-quota-bar
codex-quota-bar demo
```

Install **one** panel integration:

- **GNOME:** copy `share/gnome` to `~/.local/share/gnome-shell/extensions/quota-bar@codexquotabar.local` (create parent directories first). Log out and back in, then run `gnome-extensions enable quota-bar@codexquotabar.local`.
- **KDE Plasma 6:** install the widget-picker icon with `install -Dm644 share/icons/hicolor/scalable/apps/org.codexquotabar.panel.svg "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps/org.codexquotabar.panel.svg"`. Run `kpackagetool6 -t Plasma/Applet -i share/plasma`, then add **QuotaBar** to the panel. The panel icon is bundled with the widget. The widget uses the Plasma 5 Support executable data engine.

Click the indicator to sign in. The helper caches usage for ten minutes. To remove the panel integration, disable the GNOME extension or remove the Plasma widget. Sign out before uninstalling to clear the stored credential.
