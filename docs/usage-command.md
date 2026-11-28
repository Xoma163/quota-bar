# Read Codex limits from a local command

English · [Русский](usage-command.ru.md) · [Back to README](../README.md)

Command mode replaces QuotaBar’s direct OpenAI usage requests. QuotaBar does not require its own OpenAI sign-in in this mode; the command manages its own data source and authentication.

## Setup

1. Open **Settings → OpenAI Codex → Usage source**, at the bottom of the tab.
2. Check **Use a command instead of API requests** to unlock the editor. Enter a trusted command. Use `cmd.exe` syntax on Windows and `/bin/sh` syntax on macOS and Linux. Prefer absolute paths to scripts or executables.
3. Click **Save command** to activate the mode. QuotaBar runs the saved command in the background without a terminal, on each scheduled or manual refresh. Unchecking the box saves the current text and switches back to the API immediately.

Run only commands you trust. They run with your user permissions and can access your files. Do not put passwords or tokens in the saved command or its output.

## Output format

Exit with code `0` and write exactly one UTF-8 JSON object to stdout, without logs. The command has 5 seconds and a 256 KiB stdout limit. Use a nonzero exit code on failure rather than returning fake zero values.

```json
{
  "observed_at": 1795838400,
  "account": { "email": "user@example.com" },
  "windows": [
    { "windowDurationMins": 10080, "usedPercent": 85, "resetsAt": 1796028388 },
    { "windowDurationMins": 300, "usedPercent": 40, "resetsAt": 1795849200 }
  ],
  "resets": {
    "availableCount": 2,
    "expiresAt": [1797115414, 1798265721]
  }
}
```

- `observed_at`: when the data was collected. If the command reads a cache, return the original collection time, not the current time.
- `account.email`: full email shown in QuotaBar. `login` and `nickname` are ignored.
- `windows`: use `windowDurationMins: 10080` for weekly and `300` for five-hour. Order does not matter. Send at most one reading per supported window. Other durations are ignored.
- `usedPercent`: integer from `0` to `100`. The example shows 15% weekly and 60% five-hour remaining. Omit unknown windows or return `null` for `usedPercent`.
- `resetsAt`: automatic reset time. Omit it or return `null` if unknown; QuotaBar still shows the percentage.
- `resets.availableCount`: number of available manual resets. `resets.expiresAt` lists their expiration times; an entry can be `null` if its expiration is unknown.

Use Unix seconds, not milliseconds, for all timestamps. Optional values can be omitted or set to `null`. An explicit zero is real data, not a placeholder for an unknown value.
