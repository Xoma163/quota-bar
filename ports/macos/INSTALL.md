# First launch on macOS

English · [Русский](INSTALL.ru.md)

1. Download `QuotaBar-macos-universal.zip` from the [QuotaBar releases page](https://github.com/Xoma163/quota-bar/releases). The same archive works on Intel and Apple Silicon Macs.
2. Unzip it, move `QuotaBar.app` to **Applications**, and open it. Look for the indicator in the menu bar; no separate window opens at launch.

## If macOS cannot verify the developer

A build without Apple notarization can trigger this warning. If you downloaded the official release and trust it, try opening the app once. Then open **System Settings → Privacy & Security**, find the message about QuotaBar, choose **Open Anyway**, and confirm. On macOS Monterey, use **System Preferences → Security & Privacy → General**.

Do not disable Gatekeeper. If macOS says the app contains malware or is damaged, do not override that warning. Delete the copy and download the archive again. On a managed Mac, contact your administrator if policy blocks the app.
