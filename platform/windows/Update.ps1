param(
    [switch]$Check,
    [switch]$SelfTest,
    [int]$ProcessId = 0,
    [string]$CurrentVersion = "0.4.0",
    [string]$CurrentCommit = "unknown"
)
$ErrorActionPreference = "Stop"
$Repo = "mgood7124/cpusim"
$ApiHeaders = @{ "Accept" = "application/vnd.github+json"; "User-Agent" = "CPUSim-Updater" }

function Get-LatestManifest {
    $releases = Invoke-RestMethod -Uri "https://api.github.com/repos/$Repo/releases?per_page=30" -Headers $ApiHeaders -TimeoutSec 20
    $release = $releases | Where-Object { -not $_.draft } | Select-Object -First 1
    if (-not $release) { throw "No published CPUSim release was found." }
    $asset = $release.assets | Where-Object { $_.name -eq "update-manifest.json" } | Select-Object -First 1
    if (-not $asset) { throw "The latest release does not contain update-manifest.json." }
    $manifest = Invoke-RestMethod -Uri $asset.browser_download_url -Headers $ApiHeaders -TimeoutSec 20
    if ($manifest.schema -ne 1 -or -not $manifest.version -or -not $manifest.commit -or
        -not $manifest.assets.windows_x64 -or -not $manifest.sha256.windows_x64) {
        throw "The update manifest is incomplete or unsupported."
    }
    if ($manifest.assets.windows_x64 -notmatch '^https://github\.com/mgood7124/cpusim/releases/download/[^/]+/CPUSim\.exe    return @{ Release = $release; Manifest = $manifest }
}

if ($SelfTest) {
    if (-not (Get-Command Invoke-RestMethod) -or -not (Get-Command Get-FileHash)) { throw "Required PowerShell commands are unavailable." }
    Write-Output "CPUSim updater self-test passed."
    exit 0
}

if (-not $Check) { throw "Specify -Check." }
Add-Type -AssemblyName System.Windows.Forms
try {
    $result = Get-LatestManifest
    $manifest = $result.Manifest
    if ($manifest.version -eq $CurrentVersion -and $manifest.commit -eq $CurrentCommit) {
        [System.Windows.Forms.MessageBox]::Show("CPUSim is up to date (v$CurrentVersion).", "CPUSim Updates", "OK", "Information") | Out-Null
        exit 0
    }
    $shortCommit = $manifest.commit.Substring(0, [Math]::Min(12, $manifest.commit.Length))
    $message = "An update is available." + [Environment]::NewLine + [Environment]::NewLine +
        "Installed: v$CurrentVersion" + [Environment]::NewLine +
        "Available: v$($manifest.version)" + [Environment]::NewLine +
        "Commit: $shortCommit" + [Environment]::NewLine + [Environment]::NewLine +
        "Download and install it now?"
    $answer = [System.Windows.Forms.MessageBox]::Show($message, "CPUSim Update Available", "YesNo", "Information")
    if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) { exit 0 }

    $exePath = Join-Path $PSScriptRoot "CPUSim.exe"
    if (-not (Test-Path -LiteralPath $exePath)) { throw "CPUSim.exe was not found beside the updater." }
    $tempExe = Join-Path $PSScriptRoot ("CPUSim.update." + [guid]::NewGuid().ToString("N") + ".exe")
    Invoke-WebRequest -Uri $manifest.assets.windows_x64 -OutFile $tempExe -Headers $ApiHeaders -TimeoutSec 120
    $actualHash = (Get-FileHash -LiteralPath $tempExe -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -ne $manifest.sha256.windows_x64.ToLowerInvariant()) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable failed SHA-256 verification. The installed application was not changed."
    }
    if ((Get-Item -LiteralPath $tempExe).Length -lt 100000) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable is unexpectedly small."
    }

    [System.Windows.Forms.MessageBox]::Show(
        "The update has been downloaded and verified. CPUSim will close briefly while the executable is replaced. A backup will be retained for rollback.",
        "Installing CPUSim Update", "OK", "Information") | Out-Null
    if ($ProcessId -gt 0) {
        $process = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
        if ($process) {
            $process.CloseMainWindow() | Out-Null
            if (-not $process.WaitForExit(10000)) { Stop-Process -Id $ProcessId -Force; $process.WaitForExit() }
        }
    }
    $backup = "$exePath.previous"
    if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force }
    try {
        Move-Item -LiteralPath $exePath -Destination $backup
        Move-Item -LiteralPath $tempExe -Destination $exePath
        Start-Process -FilePath $exePath -WorkingDirectory $PSScriptRoot
    } catch {
        if (Test-Path -LiteralPath $exePath) { Remove-Item -LiteralPath $exePath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $exePath }
        throw
    }
} catch {
    $errorText = "Update check failed:" + [Environment]::NewLine + [Environment]::NewLine + $_.Exception.Message
    [System.Windows.Forms.MessageBox]::Show($errorText, "CPUSim Update Error", "OK", "Error") | Out-Null
    exit 1
}
) {
        throw "The Windows update URL is outside the official CPUSim release repository."
    }
    if ($manifest.sha256.windows_x64 -notmatch '^[a-fA-F0-9]{64}    return @{ Release = $release; Manifest = $manifest }
}

if ($SelfTest) {
    if (-not (Get-Command Invoke-RestMethod) -or -not (Get-Command Get-FileHash)) { throw "Required PowerShell commands are unavailable." }
    Write-Output "CPUSim updater self-test passed."
    exit 0
}

if (-not $Check) { throw "Specify -Check." }
Add-Type -AssemblyName System.Windows.Forms
try {
    $result = Get-LatestManifest
    $manifest = $result.Manifest
    if ($manifest.version -eq $CurrentVersion -and $manifest.commit -eq $CurrentCommit) {
        [System.Windows.Forms.MessageBox]::Show("CPUSim is up to date (v$CurrentVersion).", "CPUSim Updates", "OK", "Information") | Out-Null
        exit 0
    }
    $shortCommit = $manifest.commit.Substring(0, [Math]::Min(12, $manifest.commit.Length))
    $message = "An update is available." + [Environment]::NewLine + [Environment]::NewLine +
        "Installed: v$CurrentVersion" + [Environment]::NewLine +
        "Available: v$($manifest.version)" + [Environment]::NewLine +
        "Commit: $shortCommit" + [Environment]::NewLine + [Environment]::NewLine +
        "Download and install it now?"
    $answer = [System.Windows.Forms.MessageBox]::Show($message, "CPUSim Update Available", "YesNo", "Information")
    if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) { exit 0 }

    $exePath = Join-Path $PSScriptRoot "CPUSim.exe"
    if (-not (Test-Path -LiteralPath $exePath)) { throw "CPUSim.exe was not found beside the updater." }
    $tempExe = Join-Path $PSScriptRoot ("CPUSim.update." + [guid]::NewGuid().ToString("N") + ".exe")
    Invoke-WebRequest -Uri $manifest.assets.windows_x64 -OutFile $tempExe -Headers $ApiHeaders -TimeoutSec 120
    $actualHash = (Get-FileHash -LiteralPath $tempExe -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -ne $manifest.sha256.windows_x64.ToLowerInvariant()) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable failed SHA-256 verification. The installed application was not changed."
    }
    if ((Get-Item -LiteralPath $tempExe).Length -lt 100000) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable is unexpectedly small."
    }

    [System.Windows.Forms.MessageBox]::Show(
        "The update has been downloaded and verified. CPUSim will close briefly while the executable is replaced. A backup will be retained for rollback.",
        "Installing CPUSim Update", "OK", "Information") | Out-Null
    if ($ProcessId -gt 0) {
        $process = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
        if ($process) {
            $process.CloseMainWindow() | Out-Null
            if (-not $process.WaitForExit(10000)) { Stop-Process -Id $ProcessId -Force; $process.WaitForExit() }
        }
    }
    $backup = "$exePath.previous"
    if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force }
    try {
        Move-Item -LiteralPath $exePath -Destination $backup
        Move-Item -LiteralPath $tempExe -Destination $exePath
        Start-Process -FilePath $exePath -WorkingDirectory $PSScriptRoot
    } catch {
        if (Test-Path -LiteralPath $exePath) { Remove-Item -LiteralPath $exePath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $exePath }
        throw
    }
} catch {
    $errorText = "Update check failed:" + [Environment]::NewLine + [Environment]::NewLine + $_.Exception.Message
    [System.Windows.Forms.MessageBox]::Show($errorText, "CPUSim Update Error", "OK", "Error") | Out-Null
    exit 1
}
 -or $manifest.commit -notmatch '^[a-fA-F0-9]{40}    return @{ Release = $release; Manifest = $manifest }
}

if ($SelfTest) {
    if (-not (Get-Command Invoke-RestMethod) -or -not (Get-Command Get-FileHash)) { throw "Required PowerShell commands are unavailable." }
    Write-Output "CPUSim updater self-test passed."
    exit 0
}

if (-not $Check) { throw "Specify -Check." }
Add-Type -AssemblyName System.Windows.Forms
try {
    $result = Get-LatestManifest
    $manifest = $result.Manifest
    if ($manifest.version -eq $CurrentVersion -and $manifest.commit -eq $CurrentCommit) {
        [System.Windows.Forms.MessageBox]::Show("CPUSim is up to date (v$CurrentVersion).", "CPUSim Updates", "OK", "Information") | Out-Null
        exit 0
    }
    $shortCommit = $manifest.commit.Substring(0, [Math]::Min(12, $manifest.commit.Length))
    $message = "An update is available." + [Environment]::NewLine + [Environment]::NewLine +
        "Installed: v$CurrentVersion" + [Environment]::NewLine +
        "Available: v$($manifest.version)" + [Environment]::NewLine +
        "Commit: $shortCommit" + [Environment]::NewLine + [Environment]::NewLine +
        "Download and install it now?"
    $answer = [System.Windows.Forms.MessageBox]::Show($message, "CPUSim Update Available", "YesNo", "Information")
    if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) { exit 0 }

    $exePath = Join-Path $PSScriptRoot "CPUSim.exe"
    if (-not (Test-Path -LiteralPath $exePath)) { throw "CPUSim.exe was not found beside the updater." }
    $tempExe = Join-Path $PSScriptRoot ("CPUSim.update." + [guid]::NewGuid().ToString("N") + ".exe")
    Invoke-WebRequest -Uri $manifest.assets.windows_x64 -OutFile $tempExe -Headers $ApiHeaders -TimeoutSec 120
    $actualHash = (Get-FileHash -LiteralPath $tempExe -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -ne $manifest.sha256.windows_x64.ToLowerInvariant()) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable failed SHA-256 verification. The installed application was not changed."
    }
    if ((Get-Item -LiteralPath $tempExe).Length -lt 100000) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable is unexpectedly small."
    }

    [System.Windows.Forms.MessageBox]::Show(
        "The update has been downloaded and verified. CPUSim will close briefly while the executable is replaced. A backup will be retained for rollback.",
        "Installing CPUSim Update", "OK", "Information") | Out-Null
    if ($ProcessId -gt 0) {
        $process = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
        if ($process) {
            $process.CloseMainWindow() | Out-Null
            if (-not $process.WaitForExit(10000)) { Stop-Process -Id $ProcessId -Force; $process.WaitForExit() }
        }
    }
    $backup = "$exePath.previous"
    if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force }
    try {
        Move-Item -LiteralPath $exePath -Destination $backup
        Move-Item -LiteralPath $tempExe -Destination $exePath
        Start-Process -FilePath $exePath -WorkingDirectory $PSScriptRoot
    } catch {
        if (Test-Path -LiteralPath $exePath) { Remove-Item -LiteralPath $exePath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $exePath }
        throw
    }
} catch {
    $errorText = "Update check failed:" + [Environment]::NewLine + [Environment]::NewLine + $_.Exception.Message
    [System.Windows.Forms.MessageBox]::Show($errorText, "CPUSim Update Error", "OK", "Error") | Out-Null
    exit 1
}
) {
        throw "The update manifest contains an invalid checksum or commit identity."
    }
    return @{ Release = $release; Manifest = $manifest }
}

if ($SelfTest) {
    if (-not (Get-Command Invoke-RestMethod) -or -not (Get-Command Get-FileHash)) { throw "Required PowerShell commands are unavailable." }
    Write-Output "CPUSim updater self-test passed."
    exit 0
}

if (-not $Check) { throw "Specify -Check." }
Add-Type -AssemblyName System.Windows.Forms
try {
    $result = Get-LatestManifest
    $manifest = $result.Manifest
    if ($manifest.version -eq $CurrentVersion -and $manifest.commit -eq $CurrentCommit) {
        [System.Windows.Forms.MessageBox]::Show("CPUSim is up to date (v$CurrentVersion).", "CPUSim Updates", "OK", "Information") | Out-Null
        exit 0
    }
    $shortCommit = $manifest.commit.Substring(0, [Math]::Min(12, $manifest.commit.Length))
    $message = "An update is available." + [Environment]::NewLine + [Environment]::NewLine +
        "Installed: v$CurrentVersion" + [Environment]::NewLine +
        "Available: v$($manifest.version)" + [Environment]::NewLine +
        "Commit: $shortCommit" + [Environment]::NewLine + [Environment]::NewLine +
        "Download and install it now?"
    $answer = [System.Windows.Forms.MessageBox]::Show($message, "CPUSim Update Available", "YesNo", "Information")
    if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) { exit 0 }

    $exePath = Join-Path $PSScriptRoot "CPUSim.exe"
    if (-not (Test-Path -LiteralPath $exePath)) { throw "CPUSim.exe was not found beside the updater." }
    $tempExe = Join-Path $PSScriptRoot ("CPUSim.update." + [guid]::NewGuid().ToString("N") + ".exe")
    Invoke-WebRequest -Uri $manifest.assets.windows_x64 -OutFile $tempExe -Headers $ApiHeaders -TimeoutSec 120
    $actualHash = (Get-FileHash -LiteralPath $tempExe -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actualHash -ne $manifest.sha256.windows_x64.ToLowerInvariant()) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable failed SHA-256 verification. The installed application was not changed."
    }
    if ((Get-Item -LiteralPath $tempExe).Length -lt 100000) {
        Remove-Item -LiteralPath $tempExe -Force -ErrorAction SilentlyContinue
        throw "Downloaded executable is unexpectedly small."
    }

    [System.Windows.Forms.MessageBox]::Show(
        "The update has been downloaded and verified. CPUSim will close briefly while the executable is replaced. A backup will be retained for rollback.",
        "Installing CPUSim Update", "OK", "Information") | Out-Null
    if ($ProcessId -gt 0) {
        $process = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
        if ($process) {
            $process.CloseMainWindow() | Out-Null
            if (-not $process.WaitForExit(10000)) { Stop-Process -Id $ProcessId -Force; $process.WaitForExit() }
        }
    }
    $backup = "$exePath.previous"
    if (Test-Path -LiteralPath $backup) { Remove-Item -LiteralPath $backup -Force }
    try {
        Move-Item -LiteralPath $exePath -Destination $backup
        Move-Item -LiteralPath $tempExe -Destination $exePath
        Start-Process -FilePath $exePath -WorkingDirectory $PSScriptRoot
    } catch {
        if (Test-Path -LiteralPath $exePath) { Remove-Item -LiteralPath $exePath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath $backup) { Move-Item -LiteralPath $backup -Destination $exePath }
        throw
    }
} catch {
    $errorText = "Update check failed:" + [Environment]::NewLine + [Environment]::NewLine + $_.Exception.Message
    [System.Windows.Forms.MessageBox]::Show($errorText, "CPUSim Update Error", "OK", "Error") | Out-Null
    exit 1
}
