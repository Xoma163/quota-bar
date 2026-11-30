# QuotaBar

[English](README.md) · Русский

QuotaBar показывает недельный и пятичасовой лимиты OpenAI Codex без открытия браузера.

| Платформа | Индикатор |
| --- | --- |
| Windows | <img src="docs/screenshots/windows-taskbar.png" height="30" alt="QuotaBar на панели задач Windows" style="display:inline-block;margin:0;vertical-align:middle"> |
| macOS | <img src="docs/screenshots/macos-menubar.png" height="30" alt="QuotaBar в строке меню macOS" style="display:inline-block;margin:0;vertical-align:middle"> |
| Linux (KDE Plasma) | <img src="docs/screenshots/linux-plasma-panel.png" height="30" alt="QuotaBar на панели KDE Plasma" style="display:inline-block;margin:0;vertical-align:middle"> |

**Возможности:**

- Нативный индикатор на панели задач Windows, в строке меню macOS и на панелях GNOME и KDE Plasma.
- Один или оба лимита: остаток в процентах, обратный отсчёт или дата сброса. В меню — число доступных ручных сбросов и сроки их действия, если источник их сообщает.
- Настраиваемый порог предупреждения и отдельные уведомления о восстановлении каждого лимита.
- Данные о лимитах обновляются с заданным интервалом или вручную.
- Автозапуск настраивается в разделе **Общие → Поведение**. На macOS сначала установите QuotaBar в `/Applications` или `~/Applications`. На Linux виджет остаётся на панели; настройка управляет автоматическим обновлением лимитов.
- Проверка обновлений, установка в поддерживаемых сборках и удаление из настроек.
- Чтение лимитов напрямую из OpenAI или через [доверенную локальную команду](docs/usage-command.ru.md).

**Скачать:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

На Windows запустите портативный `.exe`. Для других систем см. [первый запуск на macOS](ports/macos/INSTALL.ru.md) или [установку в GNOME и KDE](ports/linux/INSTALL.ru.md).

## Меню и настройки

<details>
<summary>Windows</summary>

![Меню QuotaBar в Windows](docs/screenshots/windows-menu.png)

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

<details>
<summary>Linux (KDE Plasma)</summary>

![Меню и индикатор QuotaBar на панели KDE Plasma](docs/screenshots/linux-plasma-menu.png)

| Общие | OpenAI Codex |
| --- | --- |
| ![Настройки индикатора в Linux](docs/screenshots/linux-plasma-general.png) | ![Настройки лимитов в Linux](docs/screenshots/linux-plasma-codex.png) |

</details>

## О проекте

QuotaBar — независимый проект, не связанный с OpenAI.

Лицензия QuotaBar — [WTFPL v2](LICENSE). Сторонние компоненты сохраняют свои лицензии.
