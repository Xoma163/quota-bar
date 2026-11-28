# QuotaBar

[English](README.md) · Русский

QuotaBar показывает недельный и пятичасовой лимиты OpenAI Codex без открытия браузера.

![Остаток лимита и время до сброса на панели задач Windows](docs/screenshots/windows-taskbar.png)

**Возможности:**

- Нативный индикатор на панели задач Windows, в строке меню macOS и на панелях GNOME и KDE Plasma.
- Один или оба лимита: остаток в процентах, обратный отсчёт или дата сброса. В меню — число доступных сбросов, если источник его сообщает.
- Настраиваемый порог предупреждения и отдельные уведомления о восстановлении каждого лимита.
- Данные о лимитах обновляются с заданным интервалом или вручную.
- Проверка обновлений, установка в поддерживаемых сборках и удаление из настроек.
- Чтение лимитов напрямую из OpenAI или через доверенную локальную команду.

**Скачать:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

На Windows запустите портативный `.exe`. Для других систем см. [первый запуск на macOS](ports/macos/INSTALL.ru.md) или [установку в GNOME и KDE](ports/linux/INSTALL.ru.md).

## FAQ

**Можно ли читать лимиты без прямых запросов QuotaBar к OpenAI?** Да. Включите доверенную локальную команду в разделе **OpenAI Codex → Источник данных**. В [руководстве по команде](docs/usage-command.ru.md) описаны настройка и формат JSON.

**Почему нет одного из лимитов или таймера?** QuotaBar показывает только те окна и даты сброса, которые сообщает источник. Нет данных — не то же самое, что остаток 0%.

## Меню и настройки

На скриншотах — предыдущие сборки. Текущие настройки могут выглядеть иначе.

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
