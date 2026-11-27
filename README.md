# QuotaBar

English · [Русский](README.ru.md)

See how much quota you have left with your AI provider without opening a browser.

![Remaining quota and reset countdown on the Windows taskbar](docs/screenshots/windows-taskbar.png)

QuotaBar shows your weekly and five-hour Codex limits side by side. Turn on alerts to know when you’re running low or when your quota recovers.

**Download:**

<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/windows.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Windows</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-x64.exe">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-windows-arm64.exe">ARM64</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/macos.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>macOS</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-macos-universal.zip">Universal</a></span></div>
<div style="display:flex;align-items:center;gap:5px;white-space:nowrap"><img src="docs/icons/linux.svg" width="16" height="16" alt="" style="display:inline-block;margin:0"> <span><strong>Linux</strong> — <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-x64.tar.gz">x64</a> · <a href="https://github.com/Xoma163/quota-bar/releases/latest/download/QuotaBar-linux-arm64.tar.gz">ARM64</a></span></div>

On Windows, just run the `.exe`. On Linux, follow the [GNOME and KDE installation guide](ports/linux/INSTALL.md).

If macOS won’t open QuotaBar, see the [Mac first-launch guide](ports/macos/INSTALL.md).

## Menu and settings

In OpenAI Codex → Connection, choose the official server, a compatible HTTPS API server, or an HTTP proxy. Testing the connection sends no token. Sign out before changing the connection. This setting does not affect your browser or GitHub updates.

In General → Check for updates, Windows offers to download the build and restart the widget. macOS builds with Sparkle and signed per-user Linux installations can also install updates. Use the package manager for system packages. To uninstall, open General → Danger Zone.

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

QuotaBar is an independent project and is not affiliated with OpenAI.

QuotaBar is licensed under the [WTFPL v2](LICENSE). Third-party components retain their own licenses.
