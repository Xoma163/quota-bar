# First launch on macOS

English · [Русский](INSTALL.ru.md)

1. Download `QuotaBar-macos-universal.zip` from the [QuotaBar releases page](https://github.com/Xoma163/quota-bar/releases). The same archive works on Intel and Apple Silicon Macs.
2. Unzip it, move `QuotaBar.app` to **Applications**, and open it. Look for the indicator in the menu bar; no separate window opens at launch.

## If macOS cannot verify the developer

**From Terminal.** If you trust the downloaded release and have moved the app to **Applications**, run this without `sudo`:

```sh
xattr -d com.apple.quarantine /Applications/QuotaBar.app && open /Applications/QuotaBar.app
```

This removes the quarantine attribute from `QuotaBar.app` only and opens the app. If macOS denies permission, use the settings option below instead of adding `sudo`. If the attribute is already absent, run `open /Applications/QuotaBar.app` instead.

**From Settings.** Try opening the app once. Then open **System Settings → Privacy & Security**, find the message about QuotaBar, choose **Open Anyway**, and confirm. On macOS Monterey, use **System Preferences → Security & Privacy → General**.

![macOS warning for QuotaBar with the Open Anyway button](../../docs/screenshots/macos-gatekeeper.png)

This does not verify the app’s safety. Do not disable Gatekeeper. If macOS says the app contains malware or is damaged, do not override that warning. Delete the copy and download the archive again. On a managed Mac, contact your administrator if policy blocks the app.
