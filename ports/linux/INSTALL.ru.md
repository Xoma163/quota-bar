# Установка QuotaBar в Linux

[English](INSTALL.md) · Русский

Скачайте архив для своей архитектуры и распакуйте его. Сборка рассчитана на Ubuntu 24.04 и совместимые дистрибутивы. Нужны GTK 3, libcurl и libsecret. Для входа нужна работающая служба Secret Service, для уведомлений — `notify-send` (пакет `libnotify-bin` в Ubuntu). Python не требуется.

## Установка для одного пользователя

Этот способ позволяет обновлять виджет из настроек без `sudo`. Для подписанных обновлений нужен архив с файлом `share/quotabar/update.pub`. Команды ниже предназначены для первой установки. Выполните их из распакованного каталога:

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

Убедитесь, что `~/.local/bin` входит в `PATH` сеанса рабочего стола. Если установлена системная версия, `~/.local/bin` должен стоять раньше её каталога. Затем выполните команды для **одной** панели в том же терминале. Если раньше устанавливали виджет копированием, сначала удалите его старую копию.

**GNOME:**

```sh
mkdir -p "$data/gnome-shell/extensions"
ln -sT "$root/current/share/gnome" "$data/gnome-shell/extensions/quota-bar@codexquotabar.local"
```

Выйдите из сеанса, войдите снова и выполните `gnome-extensions enable quota-bar@codexquotabar.local`.

**KDE Plasma 6:**

```sh
mkdir -p "$data/plasma/plasmoids"
ln -sT "$root/current/share/plasma" "$data/plasma/plasmoids/org.codexquotabar.panel"
```

Войдите в сеанс заново и добавьте **QuotaBar** на панель через список виджетов. Виджету нужен компонент Plasma 5 Support.

### Обновление

Откройте **Общие → Проверить обновления**. Для установки нужны `curl`, `openssl`, `flock`, `tar` и GNU coreutils. Программа проверит подпись и контрольную сумму архива, распакует его и только затем переключит ссылку `current`. Старую версию можно найти в `$root`. Чтобы панель подхватила обновление, может потребоваться повторный вход в сеанс.

## Ручная установка в систему

Из распакованного архива выполните:

```sh
sudo install -m 755 bin/codex-quota-bar /usr/local/bin/codex-quota-bar
codex-quota-bar demo
```

- **GNOME:** скопируйте `share/gnome` в `${XDG_DATA_HOME:-$HOME/.local/share}/gnome-shell/extensions/quota-bar@codexquotabar.local`. Войдите в сеанс заново и включите расширение командой выше.
- **KDE Plasma 6:** установите значок и виджет, затем выберите **QuotaBar** в списке виджетов:

  ```sh
  install -Dm644 share/icons/hicolor/scalable/apps/org.codexquotabar.panel.svg "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps/org.codexquotabar.panel.svg"
  kpackagetool6 -t Plasma/Applet -i share/plasma
  ```

При ручной установке обновляйте программу и виджет вручную. Если использовали пакетный менеджер, обновляйте через него.

## Вход и удаление

Нажмите на индикатор и откройте **Настройки → OpenAI Codex → Войти через браузер**. Перед удалением выйдите из аккаунта в настройках, чтобы очистить сохранённые учётные данные. Затем отключите расширение GNOME или удалите виджет Plasma.
