param([string]$Zig = 'zig', [switch]$Test, [switch]$BuildTests, [ValidateSet('native', 'x64', 'arm64')][string]$Arch = 'native')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $out = if ($Arch -eq 'native') { 'dist' } else { "dist/windows-$Arch" }
    New-Item -ItemType Directory -Force $out | Out-Null
    python tools/settings_schema.py ui/settings.json "$out/generated"
    if ($LASTEXITCODE) { throw 'Settings schema generation failed.' }
    $flags = @('-std=c++17', '-Os', '-s', '-DNOMINMAX', '-DUNICODE', '-D_UNICODE', '-Ivendor', '-Isrc')
    if ($env:GITHUB_RUN_NUMBER -match '^\d+$') { $flags += "-DQUOTABAR_BUILD=$($env:GITHUB_RUN_NUMBER)" }
    $targets = @{ x64 = 'x86_64-windows-gnu'; arm64 = 'aarch64-windows-gnu' }
    $flags += "-I$out/generated"
    if ($Arch -ne 'native') { $flags += @('-target', $targets[$Arch], '-mcpu=baseline') }
    $sources = (Get-ChildItem src -Recurse -Filter '*.cpp' -File).FullName
    $platformLibs = @('-lcrypt32')
    Push-Location "$out/generated"
    try {
        & $Zig rc /fo settings.res preferences.rc
        if ($LASTEXITCODE) { throw 'Dialog resource compilation failed.' }
    } finally { Pop-Location }
    $status = 'failed'
    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    try {
        & $Zig c++ @flags @sources -municode '-Wl,--subsystem,windows' "$out/generated/settings.res" app.manifest -luser32 -lgdi32 -ladvapi32 -lshell32 -lwinhttp -lcomctl32 -lsensapi -ldwmapi -luxtheme @platformLibs -o "$out/QuotaBar.exe"
        if ($LASTEXITCODE -ne 0) { throw 'QuotaBar build failed.' }
        $status = 'succeeded'
    } finally {
        $timer.Stop()
        Write-Host ("[$Arch] QuotaBar.exe compile/link ${status}: {0:F2} seconds" -f $timer.Elapsed.TotalSeconds)
    }
    if ($Test -or $BuildTests) {
        $status = 'failed'
        $timer.Restart()
        try {
            & $Zig c++ @flags src/update.cpp tests/windows_update_fixture.cpp -lcrypt32 -o "$out/update_test.exe"
            if ($LASTEXITCODE) { throw 'Updater fixture build failed.' }
            $status = 'succeeded'
        } finally {
            $timer.Stop()
            Write-Host ("[$Arch] update_test.exe compile/link ${status}: {0:F2} seconds" -f $timer.Elapsed.TotalSeconds)
        }
        $status = 'failed'
        $timer.Restart()
        try {
            & $Zig c++ @flags src/quota.cpp src/providers/codex/usage.cpp tests/quota_test.cpp -o "$out/quota_test.exe"
            if ($LASTEXITCODE -ne 0) { throw 'Test build failed.' }
            $status = 'succeeded'
        } finally {
            $timer.Stop()
            Write-Host ("[$Arch] quota_test.exe compile/link ${status}: {0:F2} seconds" -f $timer.Elapsed.TotalSeconds)
        }
        $status = 'failed'
        $timer.Restart()
        try {
            & $Zig c++ @flags src/account.cpp src/providers/codex/provider.cpp src/providers/codex/usage.cpp src/quota.cpp src/http_common.cpp tests/logout_test.cpp -o "$out/logout_test.exe"
            if ($LASTEXITCODE -ne 0) { throw 'Logout test build failed.' }
            $status = 'succeeded'
        } finally {
            $timer.Stop()
            Write-Host ("[$Arch] logout_test.exe compile/link ${status}: {0:F2} seconds" -f $timer.Elapsed.TotalSeconds)
        }
        & $Zig c++ @flags src/usage_command.cpp src/usage_command_process.cpp tests/usage_command_test.cpp -ladvapi32 -o "$out/usage_command_test.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Usage command test build failed.' }
    }
    if ($Test) {
        $hostArch = [System.Runtime.InteropServices.RuntimeInformation]::OSArchitecture.ToString()
        if ($Arch -eq 'native' -or $Arch -eq $hostArch) {
            python tests/windows_update_test.py "$out/update_test.exe" $hostArch.ToLowerInvariant()
            if ($LASTEXITCODE) { throw 'Update transaction test failed.' }
            & "./$out/quota_test.exe"
            if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
            & "./$out/logout_test.exe"
            if ($LASTEXITCODE -ne 0) { throw 'Logout tests failed.' }
            & "./$out/usage_command_test.exe"
            if ($LASTEXITCODE -ne 0) { throw 'Usage command tests failed.' }
        } else { Write-Host "Cross-compiled tests; run $out/quota_test.exe on Windows $Arch." }
    }
} finally {
    Pop-Location
}
