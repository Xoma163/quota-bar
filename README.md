# QuotaBar

English · [Русский](README.ru.md)

QuotaBar shows your weekly and five-hour OpenAI Codex limits without opening a browser.

![Remaining quota and reset countdown on the Windows taskbar](docs/screenshots/windows-taskbar.png)

**Features:**

- Native indicator on the Windows taskbar, macOS menu bar, and GNOME and KDE Plasma panels.
- Show one or both limits, with remaining percentage, reset countdown, or reset date. The menu shows available resets when reported.
- Set a low-quota threshold and choose recovery alerts separately for each limit.
- Quota readings refresh at the interval you choose or when you refresh manually.
- Check for updates, install them in supported builds, or uninstall from Settings.
- Read limits directly from OpenAI or from a trusted local command.

**Download:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

Run the portable `.exe` on Windows. See the [macOS first-launch guide](ports/macos/INSTALL.md) or the [GNOME and KDE installation guide](ports/linux/INSTALL.md) for other platforms.

## FAQ

**Can I get quota without connecting QuotaBar to the OpenAI API?** Yes. Enable a trusted local command under **OpenAI Codex → Usage source**. The [command guide](docs/usage-command.md) explains setup and the expected JSON.

**Why is a limit or countdown missing?** QuotaBar shows only the windows and reset times reported by the source. Missing data does not mean zero quota.

## Menu and settings

Screenshots show earlier builds; current settings may look different.

<details>
<summary>Windows</summary>

![QuotaBar menu](docs/screenshots/windows-menu.png)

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

## About the project

QuotaBar is an independent project and is not affiliated with OpenAI.

QuotaBar is licensed under the [WTFPL v2](LICENSE). Third-party components retain their own licenses.
