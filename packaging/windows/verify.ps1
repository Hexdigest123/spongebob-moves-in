#requires -Version 7.0
# Run offline on a disposable Windows CI profile. No checkout or build tools needed.
param(
    [Parameter(Mandatory)][string]$Setup,
    [Parameter(Mandatory)][string]$PlayZip
)
$ErrorActionPreference = 'Stop'
if (!$IsWindows -or $env:CI -ne 'true') { throw 'Requires a disposable Windows CI runner (CI=true).' }
foreach ($file in $Setup, $PlayZip) {
    if (![IO.Path]::IsPathFullyQualified($file)) { throw "Expected an absolute path: $file" }
    Get-FileHash -LiteralPath $file -Algorithm SHA256
}

$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\BikiniBottom.win-x64_is1'
$default = "$env:LOCALAPPDATA\Programs\Bikini Bottom"
$saves = "$env:LOCALAPPDATA\bikini-bottom"
$menu = Join-Path ([Environment]::GetFolderPath('Programs')) 'Bikini Bottom.lnk'
$desktop = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'Bikini Bottom.lnk'
foreach ($path in $key, $default, $saves, $menu, $desktop) {
    if (Test-Path -LiteralPath $path) { throw "Requires a clean profile; found $path" }
}

$temp = Join-Path ([IO.Path]::GetTempPath()) "town-$([guid]::NewGuid())"
$play = "$temp\Extracted Play"
$custom = "$temp\Custom Games\Bikini Bottom"
$silent = '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART'
$helper = Join-Path $PSScriptRoot 'package-profile.exe'
$createdProfile = $false
$snapshot = @{}
$backups = [Collections.Generic.List[string]]::new()
$shell = New-Object -ComObject WScript.Shell

function Invoke-Checked($exe, $options, [switch]$ExpectFailure, [string]$MediaError) {
    Write-Host "Running $exe $options"
    $start = [Diagnostics.ProcessStartInfo]::new($exe, $options)
    $start.UseShellExecute = $false
    $start.WorkingDirectory = Join-Path $temp 'empty'
    $start.Environment['PATH'] = "$env:SystemRoot\System32;$env:SystemRoot"
    $start.Environment['TOWN_SAVE_PATH'] = "$temp\isolated\layout.v1"
    $smoke = $options -eq '--smoke-test'
    $start.RedirectStandardOutput = $smoke
    $start.RedirectStandardError = $smoke
    $process = [Diagnostics.Process]::Start($start)
    try {
        if ($smoke) {
            $stdout = $process.StandardOutput.ReadToEndAsync()
            $stderr = $process.StandardError.ReadToEndAsync()
        }
        if (!$process.WaitForExit(120000)) {
            $process.Kill($true)
            throw "Timed out: $exe"
        }
        $code = $process.ExitCode
        if ($smoke) {
            $text = $stdout.GetAwaiter().GetResult() + $stderr.GetAwaiter().GetResult()
            Write-Host $text
            if ($MediaError) {
                if ($code -ne 1 -or !$text.Contains($MediaError)) { throw "Expected $MediaError; got exit code $code" }
            } elseif ($code -or !$text.Contains('Smoke test: decoded video and audio from 7 movies')) {
                throw "Player builds must pass smoke and decode all seven movies; got exit code $code"
            }
        } elseif ($ExpectFailure) {
            if ($code -le 0) { throw "Expected a clean failure from $exe, got $code" }
        } elseif ($code) { throw "$exe exited with $code" }
    } finally { $process.Dispose() }
}

function Test-BadMedia([string]$name, [switch]$Damage) {
    $path = Join-Path $play $name
    $backup = Join-Path $temp 'original'
    [IO.File]::Move($path, $backup)
    try {
        $reason = 'missing'
        if ($Damage) {
            $reason = 'SHA-256 mismatch'
            $bytes = [IO.File]::ReadAllBytes($backup)
            $bytes[0] = $bytes[0] -bxor 1
            [IO.File]::WriteAllBytes($path, $bytes)
        }
        Invoke-Checked "$play\bikini-bottom.exe" '--smoke-test' -MediaError "Smoke test: media ${reason}: $name"
    } finally { [IO.File]::Move($backup, $path, $true) }
}

function Test-Profile($dir) {
    foreach ($name in $snapshot.Keys) {
        $path = Join-Path $dir $name
        if ((Get-FileHash -LiteralPath $path).Hash -ne $snapshot[$name]) { throw "Changed save: $path" }
    }
    Invoke-Checked $helper "verify `"$dir`""
}

function Test-Saves([switch]$Installed) {
    Test-Profile $saves
    $dirs = @(Get-ChildItem -LiteralPath "$saves\Backups" -Directory -Force)
    if ($dirs.Count -ne ($backups.Count + [int]$Installed.IsPresent)) {
        throw "Unexpected backup count: $($dirs.Count)"
    }
    foreach ($dir in $backups) {
        if ($dir -notin $dirs.FullName) { throw "Lost backup: $dir" }
    }
    foreach ($dir in $dirs) {
        if ($dir.FullName -notin $backups) { $backups.Add($dir.FullName) }
        Test-Profile $dir.FullName
    }
}

function Test-Install($dir, [bool]$withDesktop) {
    if ((Get-ItemPropertyValue -LiteralPath $key -Name InstallLocation).TrimEnd('\') -ne $dir) {
        throw "Unexpected installation directory; expected $dir"
    }
    if ((Test-Path -LiteralPath $desktop) -ne $withDesktop) { throw 'Wrong desktop shortcut state' }
    $links = @($menu)
    if ($withDesktop) { $links += $desktop }
    foreach ($link in $links) {
        if ($shell.CreateShortcut($link).TargetPath -ne "$dir\bikini-bottom.exe") {
            throw "Missing or incorrect shortcut: $link"
        }
    }
    $files = Get-ChildItem -LiteralPath $dir -File -Recurse -Force
    $count = 0
    foreach ($file in $files) {
        $name = [IO.Path]::GetRelativePath($dir, $file.FullName)
        if ($name -match '^unins000\.(exe|dat|msg)$') { continue }
        if ($hashes[$name] -ne (Get-FileHash -LiteralPath $file.FullName).Hash) {
            throw "Unexpected or different installed file: $name"
        }
        $count++
    }
    if ($count -ne $hashes.Count) { throw "Expected $($hashes.Count) payload files, found $count" }
    Write-Host "Matched $count files; installed bytes including uninstaller: $(($files | Measure-Object Length -Sum).Sum)"
    Invoke-Checked "$dir\bikini-bottom.exe" '--smoke-test'
    Test-Saves -Installed
}

function Remove-Installation($dir) {
    Invoke-Checked "$dir\unins000.exe" $silent
    # Inno's temporary second process removes the original EXE after it exits.
    $deadline = [DateTime]::UtcNow.AddSeconds(15)
    while ((Test-Path -LiteralPath $dir) -and [DateTime]::UtcNow -lt $deadline) {
        Start-Sleep -Milliseconds 100
    }
    foreach ($path in $key, $menu, $desktop, $dir) {
        if (Test-Path -LiteralPath $path) { throw "Left after uninstall: $path" }
    }
    Test-Saves
}

$null = New-Item -ItemType Directory -Path $temp
try {
    $null = New-Item -ItemType Directory -Path "$temp\empty", "$temp\isolated"
    [IO.Compression.ZipFile]::ExtractToDirectory($PlayZip, $play)
    $hashes = @{}
    foreach ($file in Get-ChildItem -LiteralPath $play -File -Recurse -Force) {
        $hashes[[IO.Path]::GetRelativePath($play, $file.FullName)] = (Get-FileHash -LiteralPath $file.FullName).Hash
    }
    Invoke-Checked "$play\bikini-bottom.exe" '--smoke-test'
    # Restore the original file after each negative control on the extracted Play copy.
    Test-BadMedia 'assets/moves-in/shared/video/1_intro.m4v'
    Test-BadMedia 'assets/moves-in/shared/frames/building/PerfumeShop.png'
    Test-BadMedia 'assets/desktop/rigs/manray.rig' -Damage

    # Simulate an existing player's files before the first install.
    Invoke-Checked $helper "create `"$saves`""
    $createdProfile = $true
    foreach ($suffix in '', '.town1', '.town2', '.town3', '.audio') {
        $name = "layout.v1$suffix"
        $snapshot[$name] = (Get-FileHash -LiteralPath "$saves\$name").Hash
    }
    # A failed snapshot must stop the installation before any files change.
    Set-Content -LiteralPath "$saves\Backups" -Value 'Blocked backup path'
    Invoke-Checked $Setup "$silent /DIR=`"$custom`"" -ExpectFailure
    if (Test-Path -LiteralPath "$custom\bikini-bottom.exe") { throw 'Installed without a backup' }
    Test-Profile $saves
    Remove-Item -LiteralPath "$saves\Backups"
    Invoke-Checked $Setup "$silent /DIR=`"$custom`" /MERGETASKS=!desktopicon"
    Test-Install $custom $false
    # Neither a running game nor a newer installation should be touched.
    $running = [Threading.Mutex]::new($false, 'BikiniBottom.win-x64.Running')
    try {
        Invoke-Checked $Setup $silent -ExpectFailure
    } finally { $running.Dispose() }
    Test-Saves
    $originalVersion = Get-ItemPropertyValue -LiteralPath $key -Name DisplayVersion
    try {
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value '99.0.0'
        Invoke-Checked $Setup $silent -ExpectFailure
    } finally {
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value $originalVersion
    }
    Test-Saves
    # Exercise previous-directory discovery and replacement of an existing file.
    Set-Content -LiteralPath "$custom\controls.txt" -Value 'previous version'
    Invoke-Checked $Setup "$silent /MERGETASKS=desktopicon"
    Test-Install $custom $true
    Invoke-Checked $Setup "$silent /MERGETASKS=!desktopicon"
    Test-Install $custom $false
    Remove-Installation $custom

    Invoke-Checked $Setup $silent
    Test-Install $default $false
    Remove-Installation $default
} finally {
    foreach ($dir in $custom, $default) {
        if (Test-Path -LiteralPath "$dir\unins000.exe") {
            try { Remove-Installation $dir } catch { Write-Warning $_ }
        }
    }
    if ($createdProfile -and (Test-Path -LiteralPath $saves)) {
        Remove-Item -LiteralPath $saves -Recurse -Force
    }
    Remove-Item -LiteralPath $temp -Recurse -Force
}
