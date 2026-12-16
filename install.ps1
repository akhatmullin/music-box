# Music Box installer for Windows (PowerShell 5.1+).
#
#   Install or update:
#     irm https://raw.githubusercontent.com/akhatmullin/music-box/main/install.ps1 | iex
#
#   Uninstall:
#     & ([scriptblock]::Create((irm https://raw.githubusercontent.com/akhatmullin/music-box/main/install.ps1))) -Uninstall
#   or Settings > Apps > Installed apps > Music Box > Uninstall.
#
# Installs per user, no admin rights needed:
#   %LOCALAPPDATA%\Programs\Music Box\    the app and its MIDI library
#   Start Menu shortcut "Music Box", the folder on your user PATH (command: music-box),
#   and an entry in Settings > Apps so it can be removed like any other app.

param(
    [switch]$Uninstall,
    [string]$Version = "",     # e.g. v1.2.0; default: latest release
    [switch]$Help
)

$ErrorActionPreference = "Stop"
$ProgressPreference    = "SilentlyContinue"   # Invoke-WebRequest is far faster without it

$Repo      = "akhatmullin/music-box"
$Asset     = "music-box-windows-x64.zip"
$AppDir    = Join-Path $env:LOCALAPPDATA "Programs\Music Box"
$Exe       = Join-Path $AppDir "music-box.exe"
$Shortcut  = Join-Path ([Environment]::GetFolderPath("Programs")) "Music Box.lnk"
$UninstKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\music-box"

function Step($m) { Write-Host "==> " -ForegroundColor Blue -NoNewline; Write-Host $m }
function Ok($m)   { Write-Host "OK  " -ForegroundColor Green -NoNewline; Write-Host $m }
function Fail($m) { Write-Host "Error: $m" -ForegroundColor Red; throw $m }

function Get-InstalledVersion {
    if (Test-Path $Exe) {
        try { return ((& $Exe --version) -split ' ')[-1] } catch { return "" }
    }
    return ""
}

function Get-UserPath  { [Environment]::GetEnvironmentVariable("Path", "User") }
function Set-UserPath($p) { [Environment]::SetEnvironmentVariable("Path", $p, "User") }

function Install-MusicBox {
    $before = Get-InstalledVersion
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

    if ($env:MUSIC_BOX_DOWNLOAD_BASE) { $base = $env:MUSIC_BOX_DOWNLOAD_BASE.TrimEnd('/') }
    elseif ($Version)                { $base = "https://github.com/$Repo/releases/download/$Version" }
    else                             { $base = "https://github.com/$Repo/releases/latest/download" }

    $tmp = Join-Path ([IO.Path]::GetTempPath()) ("music-box-" + [Guid]::NewGuid())
    New-Item -ItemType Directory -Path $tmp | Out-Null
    try {
        Step "Downloading $Asset"
        $zip  = Join-Path $tmp $Asset
        $sums = Join-Path $tmp "SHA256SUMS.txt"
        try {
            Invoke-WebRequest -UseBasicParsing -Uri "$base/$Asset" -OutFile $zip
            Invoke-WebRequest -UseBasicParsing -Uri "$base/SHA256SUMS.txt" -OutFile $sums
        } catch {
            Fail "could not download Music Box from $base ($($_.Exception.Message))"
        }

        $want = ""
        foreach ($line in Get-Content $sums) {
            $parts = $line -split '\s+', 2
            if ($parts.Count -eq 2 -and $parts[1].TrimStart('*') -eq $Asset) { $want = $parts[0] }
        }
        if (-not $want) { Fail "no checksum listed for $Asset." }
        $got = (Get-FileHash -Algorithm SHA256 $zip).Hash
        if ($got -ne $want) { Fail "checksum mismatch for $Asset - the download may be corrupted. Please try again." }
        Ok "Checksum verified"

        Expand-Archive -Path $zip -DestinationPath (Join-Path $tmp "unpack")
        $staged = Join-Path $tmp "unpack\music-box"
        if (-not (Test-Path (Join-Path $staged "music-box.exe"))) { Fail "unexpected archive layout in $Asset." }

        Step "Installing to $AppDir"
        New-Item -ItemType Directory -Force -Path (Split-Path $AppDir) | Out-Null
        $old = Join-Path $tmp "previous"
        if (Test-Path $AppDir) {
            try { Move-Item $AppDir $old }
            catch { Fail "could not replace $AppDir - is Music Box still running? Close it and try again." }
        }
        try { Move-Item $staged $AppDir }
        catch { if (Test-Path $old) { Move-Item $old $AppDir }; Fail "could not write to $AppDir" }

        # Uninstaller used by Settings > Apps.
        $uninst = Join-Path $AppDir "uninstall.ps1"
        Set-Content -Path $uninst -Encoding UTF8 -Value @"
# Removes Music Box (written by install.ps1).
`$ErrorActionPreference = 'SilentlyContinue'
Get-Process music-box | Stop-Process -Force
Remove-Item -Force '$Shortcut'
Remove-Item -Recurse -Force '$UninstKey'
`$p = [Environment]::GetEnvironmentVariable('Path','User')
if (`$p) { [Environment]::SetEnvironmentVariable('Path', ((`$p -split ';' | Where-Object { `$_ -and `$_ -ne '$AppDir' }) -join ';'), 'User') }
Set-Location `$env:TEMP
Remove-Item -Recurse -Force '$AppDir'
Write-Host 'Music Box uninstalled.'
"@

        # Start Menu shortcut.
        $ws  = New-Object -ComObject WScript.Shell
        $lnk = $ws.CreateShortcut($Shortcut)
        $lnk.TargetPath       = $Exe
        $lnk.WorkingDirectory = $AppDir
        $lnk.Description      = "Music Box - FM-synthesized movie, TV and game themes"
        $lnk.Save()

        # Command on PATH (new terminals).
        $path = Get-UserPath
        if (-not (($path -split ';') -contains $AppDir)) {
            Set-UserPath ((@($path -split ';' | Where-Object { $_ }) + $AppDir) -join ';')
        }

        $after = Get-InstalledVersion

        # Settings > Apps entry.
        New-Item -Path $UninstKey -Force | Out-Null
        $props = @{
            DisplayName     = "Music Box"
            DisplayVersion  = $after
            Publisher       = "Aleksei Khatmullin"
            InstallLocation = $AppDir
            DisplayIcon     = $Exe
            URLInfoAbout    = "https://github.com/$Repo"
            UninstallString = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$uninst`""
        }
        foreach ($k in $props.Keys) { Set-ItemProperty -Path $UninstKey -Name $k -Value $props[$k] }
        Set-ItemProperty -Path $UninstKey -Name NoModify -Value 1 -Type DWord
        Set-ItemProperty -Path $UninstKey -Name NoRepair -Value 1 -Type DWord

        Write-Host ""
        if (-not $before)          { Ok "Music Box $after installed." }
        elseif ($before -eq $after){ Ok "Music Box $after reinstalled (already up to date)." }
        else                       { Ok "Music Box updated: $before -> $after." }
        Write-Host ""
        Write-Host "  Start it from the Start Menu (Music Box), or type  music-box  in a NEW terminal window."
        Write-Host "  Update:    run this installer again"
        Write-Host "  Uninstall: Settings > Apps > Music Box, or run the installer with -Uninstall"
    }
    finally {
        Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
    }
}

function Uninstall-MusicBox {
    $found = $false
    Get-Process music-box -ErrorAction SilentlyContinue | Stop-Process -Force
    if (Test-Path $Shortcut)  { Remove-Item -Force $Shortcut; $found = $true }
    if (Test-Path $UninstKey) { Remove-Item -Recurse -Force $UninstKey; $found = $true }
    $path = Get-UserPath
    if ($path -and (($path -split ';') -contains $AppDir)) {
        Set-UserPath (($path -split ';' | Where-Object { $_ -and $_ -ne $AppDir }) -join ';')
        $found = $true
    }
    if (Test-Path $AppDir) { Remove-Item -Recurse -Force $AppDir; $found = $true }
    if ($found) { Ok "Music Box uninstalled." }
    else        { Ok "Music Box is not installed - nothing to remove." }
}

if ($Help) {
    Write-Host "Usage: install.ps1 [-Uninstall] [-Version <tag>]"
    Write-Host "  (no options)    install Music Box, or update it to the latest release"
    Write-Host "  -Uninstall      remove Music Box"
    Write-Host "  -Version <tag>  install a specific release, e.g. v1.2.0"
}
elseif ($Uninstall) { Uninstall-MusicBox }
else                { Install-MusicBox }
