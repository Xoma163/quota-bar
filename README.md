# QuotaBar

English · [Русский](README.ru.md)

QuotaBar shows your weekly and five-hour OpenAI Codex limits without opening a browser.

| Platform | Indicator |
| --- | --- |
| Windows | <img src="docs/screenshots/windows-taskbar.png" height="30" alt="QuotaBar on the Windows taskbar" style="display:inline-block;margin:0;vertical-align:middle"> |
| macOS | <img src="docs/screenshots/macos-menubar.png" height="30" alt="QuotaBar in the macOS menu bar" style="display:inline-block;margin:0;vertical-align:middle"> |
| Linux (KDE Plasma) | <img src="docs/screenshots/linux-plasma-panel.png" height="30" alt="QuotaBar on the KDE Plasma panel" style="display:inline-block;margin:0;vertical-align:middle"> |

**Features:**

- Native indicator on the Windows taskbar, macOS menu bar, and GNOME and KDE Plasma panels.
- Show one or both limits, with remaining percentage, reset countdown, or reset date. The menu shows available manual resets and their expiration dates when reported.
- Set a low-quota threshold and choose recovery alerts separately for each limit.
- Quota readings refresh at the interval you choose or when you refresh manually.
- Control startup under **General → Behavior**. On macOS, install QuotaBar in `/Applications` or `~/Applications` first. On Linux, the panel widget stays visible; the setting controls automatic quota refresh.
- Check for updates, install them in supported builds, or uninstall from Settings.
- Read limits directly from OpenAI or from a [trusted local command](docs/usage-command.md).

**Download:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

Run the portable `.exe` on Windows. See the [macOS first-launch guide](ports/macos/INSTALL.md) or the [GNOME and KDE installation guide](ports/linux/INSTALL.md) for other platforms.

## Menu and settings

<details>
<summary>Windows</summary>

![QuotaBar menu on Windows](docs/screenshots/windows-menu.png)

| General | OpenAI Codex |
| --- | --- |
| ![Indicator settings](docs/screenshots/windows-general.png) | ![Quota settings](docs/screenshots/windows-codex.png) |

</details>

<details>
<summary>macOS</summary>

![QuotaBar menu in the macOS menu bar](docs/screenshots/macos-menu.png)

| General | OpenAI Codex |
| --- | --- |
| ![Indicator settings on macOS](docs/screenshots/macos-general.png) | ![Quota settings on macOS](docs/screenshots/macos-codex.png) |

</details>

<details>
<summary>Linux (KDE Plasma)</summary>

![QuotaBar menu and indicator on the KDE Plasma panel](docs/screenshots/linux-plasma-menu.png)

| General | OpenAI Codex |
| --- | --- |
| ![Indicator settings on Linux](docs/screenshots/linux-plasma-general.png) | ![Quota settings on Linux](docs/screenshots/linux-plasma-codex.png) |

</details>

## About the project

QuotaBar is an independent project and is not affiliated with OpenAI.

QuotaBar is licensed under the [WTFPL v2](LICENSE). Third-party components retain their own licenses.
