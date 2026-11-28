# QuotaBar

[English](README.md) · Русский

Смотрите, сколько осталось лимита у вашего AI-провайдера, не открывая браузер.

![Остаток лимита и время до сброса на панели задач Windows](docs/screenshots/windows-taskbar.png)

QuotaBar показывает недельный и пятичасовой лимиты Codex рядом. Включите уведомления, чтобы узнать, когда лимит почти исчерпан или снова доступен.

**Возможности:**

- Чтение лимитов из официального API или через доверенную локальную команду. Во вкладке **OpenAI Codex** сохраните команду и включите режим команды. Она запускается без терминала и должна вывести один объект JSON в UTF-8 за пять секунд. Пропущенные поля и `null` означают «неизвестно», а не ноль.
  Пример вывода: `{"observed_at":1795838400,"account":{"email":"user@example.com"},"windows":[{"windowDurationMins":10080,"usedPercent":85,"resetsAt":1796028388}],"resets":{"availableCount":2,"expiresAt":[1797115414,1798265721]}}`. Для пятичасового окна укажите `300`. Даты — Unix-секунды. `account.email` необязателен; логины игнорируются.
- Нативный индикатор на панели задач Windows, в строке меню macOS и на панелях GNOME и KDE Plasma.
- Один или оба лимита: остаток в процентах, обратный отсчёт или дата сброса. В меню — число доступных сбросов.
- Настраиваемый порог предупреждения и отдельные уведомления о восстановлении каждого лимита.
- Данные о лимитах обновляются с заданным интервалом или вручную.
- Проверка обновлений, установка в поддерживаемых сборках и удаление из настроек.

**Скачать:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

На Windows достаточно запустить `.exe`. Для Linux есть [инструкция по установке в GNOME и KDE](ports/linux/INSTALL.ru.md).

Если macOS не открывает QuotaBar, см. [инструкцию для Mac](ports/macos/INSTALL.ru.md).

## Меню и настройки

<details>
<summary>Windows</summary>

![Меню QuotaBar](docs/screenshots/windows-menu.png)

| Общие | OpenAI Codex |
| --- | --- |
| ![Настройки индикатора](docs/screenshots/windows-general.png) | ![Настройки лимитов](docs/screenshots/windows-codex.png) |

</details>

<details>
<summary>macOS</summary>

![Меню QuotaBar в строке меню macOS](docs/screenshots/macos-menu.png)

| Общие | OpenAI Codex |
| --- | --- |
| ![Настройки индикатора в macOS](docs/screenshots/macos-general.png) | ![Настройки лимитов в macOS](docs/screenshots/macos-codex.png) |

</details>

## О проекте

QuotaBar — независимый проект, не связанный с OpenAI.

Лицензия QuotaBar — [WTFPL v2](LICENSE). Сторонние компоненты сохраняют свои лицензии.
