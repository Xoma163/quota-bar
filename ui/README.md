# Settings schema

Edit `settings.json` to change section order, field order, text, translations and static choices. Each row contains one control or two side-by-side buttons. The generator runs during the Windows and CMake builds. Users do not need Python. The installed application does not read an editable JSON file on startup.

Win32 uses a generated dialog resource. GTK and AppKit render a localized view model derived from the same generated field descriptors. Monitor placement and startup remain Windows-only, marked with `platform: windows`. Storage, account operations and native widgets belong to their platform adapters. A new setting with new behavior also needs a command handler; changing an existing caption or layout does not.

`COMMAND_SOURCE` is the last section of the OpenAI Codex tab. Its controls only edit command settings; the output contract is documented in the [command guide](../docs/usage-command.md) ([Русский](../docs/usage-command.ru.md)).
