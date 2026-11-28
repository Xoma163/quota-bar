# QuotaBar

English · [Русский](README.ru.md)

See how much quota you have left with your AI provider without opening a browser.

![Remaining quota and reset countdown on the Windows taskbar](docs/screenshots/windows-taskbar.png)

QuotaBar shows your weekly and five-hour Codex limits side by side. Turn on alerts to know when you’re running low or when your quota recovers.

**Features:**

- Read limits from the official API or from a trusted local shell command. Under **OpenAI Codex**, save the command and enable command mode. It runs without a terminal and must emit one UTF-8 JSON object within five seconds. Missing or `null` values mean unknown, not zero.
- Native indicator on the Windows taskbar, macOS menu bar, and GNOME and KDE Plasma panels.
- Show one or both limits as a percentage, reset countdown, or reset date. The menu also shows available resets.
- Set a low-quota threshold and choose recovery alerts separately for each limit.
- Quota readings refresh at the interval you choose or when you refresh manually.
- Check for updates, install them in supported builds, or uninstall from Settings.

Command output example: `{"observed_at":1795838400,"account":{"email":"user@example.com"},"windows":[{"windowDurationMins":10080,"usedPercent":85,"resetsAt":1796028388}],"resets":{"availableCount":2,"expiresAt":[1797115414,1798265721]}}`. Use `300` for the five-hour window. Timestamps are Unix seconds. `account.email` is optional; login names are ignored.

**Download:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

On Windows, just run the `.exe`. On Linux, follow the [GNOME and KDE installation guide](ports/linux/INSTALL.md).

If macOS won’t open QuotaBar, see the [Mac first-launch guide](ports/macos/INSTALL.md).

## Menu and settings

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
