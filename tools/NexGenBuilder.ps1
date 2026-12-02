# NexGen Builder - one window for Windows builds, the sound bank, the Mac cloud build and licensing.
# Launched by NexGen-Builder.bat in the project folder.

Add-Type -AssemblyName System.Windows.Forms
Add-Type -AssemblyName System.Drawing
[System.Windows.Forms.Application]::EnableVisualStyles()

$Root  = Split-Path -Parent $PSScriptRoot
$Tools = $PSScriptRoot
$LogDir = Join-Path $Root "build-logs"
if (-not (Test-Path $LogDir)) { New-Item -ItemType Directory -Path $LogDir | Out-Null }

# ---- Colours (identical to the CompMan Builder - OCR Audio purple) ----------------------------
$cBlack  = [System.Drawing.Color]::FromArgb(7, 6, 11)
$cPanel  = [System.Drawing.Color]::FromArgb(18, 12, 28)
$cEdge   = [System.Drawing.Color]::FromArgb(42, 25, 64)
$cDeep   = [System.Drawing.Color]::FromArgb(74, 20, 140)
$cPurple = [System.Drawing.Color]::FromArgb(123, 44, 191)
$cGlow   = [System.Drawing.Color]::FromArgb(199, 125, 255)
$cText   = [System.Drawing.Color]::FromArgb(232, 220, 255)
$cDim    = [System.Drawing.Color]::FromArgb(140, 122, 168)
$cGood   = [System.Drawing.Color]::FromArgb(125, 255, 176)
$cBad    = [System.Drawing.Color]::FromArgb(255, 122, 154)

# ---- Window (same layout as the CompMan Builder) ------------------------------------------------
$form = New-Object System.Windows.Forms.Form
$form.Text = "OCR Audio - NexGen Builder"
$form.Size = New-Object System.Drawing.Size(900, 1060)
$form.MinimumSize = New-Object System.Drawing.Size(780, 600)
$form.AutoScroll = $true
$form.StartPosition = "CenterScreen"
$form.BackColor = $cBlack
$form.ForeColor = $cText
$form.Font = New-Object System.Drawing.Font("Segoe UI", 9.5)

$logoPath = Join-Path $Root "assets\ocr_crown_purple.png"
if (Test-Path $logoPath) {
    $logoBox = New-Object System.Windows.Forms.PictureBox
    $logoBox.Image = [System.Drawing.Image]::FromFile($logoPath)
    $logoBox.SizeMode = "Zoom"
    $logoBox.Size = New-Object System.Drawing.Size(64, 64)
    $logoBox.Location = New-Object System.Drawing.Point(16, 10)
    $logoBox.BackColor = $cBlack
    $form.Controls.Add($logoBox)
}

$title = New-Object System.Windows.Forms.Label
$title.Text = "NexGen"
$title.Font = New-Object System.Drawing.Font("Segoe UI", 24, [System.Drawing.FontStyle]::Bold)
$title.ForeColor = $cGlow
$title.AutoSize = $true
$title.Location = New-Object System.Drawing.Point(86, 12)
$form.Controls.Add($title)

$subtitle = New-Object System.Windows.Forms.Label
$subtitle.Text = "OCR AUDIO  -  BUILDER  -  Windows build  +  Sound bank  +  Mac cloud build  +  Licensing"
$subtitle.ForeColor = $cDim
$subtitle.AutoSize = $true
$subtitle.Location = New-Object System.Drawing.Point(90, 58)
$form.Controls.Add($subtitle)

# ---- Log box ---------------------------------------------------------------------------------
$log = New-Object System.Windows.Forms.TextBox
$log.Multiline = $true
$log.ReadOnly = $true
$log.ScrollBars = "Vertical"
$log.WordWrap = $false
$log.BackColor = $cPanel
$log.ForeColor = $cText
$log.BorderStyle = "FixedSingle"
$log.Font = New-Object System.Drawing.Font("Consolas", 9.5)
$log.Location = New-Object System.Drawing.Point(290, 92)
$log.Size = New-Object System.Drawing.Size(580, 740)
$log.Anchor = "Top, Bottom, Left, Right"
$form.Controls.Add($log)

$status = New-Object System.Windows.Forms.Label
$status.Text = "Ready."
$status.ForeColor = $cDim
$status.AutoSize = $false
$status.Size = New-Object System.Drawing.Size(420, 22)
$status.Location = New-Object System.Drawing.Point(290, 842)
$status.Anchor = "Bottom, Left"
$form.Controls.Add($status)

$progress = New-Object System.Windows.Forms.ProgressBar
$progress.Style = "Marquee"
$progress.MarqueeAnimationSpeed = 0
$progress.Size = New-Object System.Drawing.Size(150, 14)
$progress.Location = New-Object System.Drawing.Point(720, 846)
$progress.Anchor = "Bottom, Right"
$form.Controls.Add($progress)

function Write-Log([string]$text) {
    $log.AppendText(($text -replace "`r?`n", "`r`n"))
}

# ---- Job runner: runs a .bat hidden, streams its log into the window ---------------------------
$script:job = $null
$script:logFile = $null
$script:logPos = 0
$script:buttons = @()
$script:afterJob = $null

function Set-Busy([bool]$busy, [string]$message) {
    foreach ($b in $script:buttons) { $b.Enabled = -not $busy }
    $progress.MarqueeAnimationSpeed = $(if ($busy) { 30 } else { 0 })
    $status.Text = $message
}

function Read-NewLog {
    if (-not $script:logFile -or -not (Test-Path $script:logFile)) { return }
    try {
        $fs = [System.IO.File]::Open($script:logFile, 'Open', 'Read', 'ReadWrite')
        $fs.Seek($script:logPos, 'Begin') | Out-Null
        $reader = New-Object System.IO.StreamReader($fs, [System.Text.Encoding]::Default)
        $new = $reader.ReadToEnd()
        $script:logPos = $fs.Position
        $reader.Close()
        if ($new.Length -gt 0) { Write-Log $new }
    } catch { }
}

$timer = New-Object System.Windows.Forms.Timer
$timer.Interval = 300
$timer.Add_Tick({
    Read-NewLog
    if ($script:job -and $script:job.HasExited) {
        Start-Sleep -Milliseconds 200
        Read-NewLog
        $code = $script:job.ExitCode
        $script:job = $null
        $timer.Stop()
        if ($code -eq 0) {
            Write-Log "`r`n--- Finished OK ---`r`n`r`n"
            Set-Busy $false "Done."
        } else {
            Write-Log "`r`n--- Finished with errors (code $code) ---`r`n`r`n"
            Set-Busy $false "Something went wrong - see the log above."
        }
        if ($script:afterJob) { & $script:afterJob; $script:afterJob = $null }
    }
})

function Start-Step([string]$label, [string]$bat, [string]$arg = "", [bool]$admin = $false) {
    if ($script:job) { return }
    $stamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $script:logFile = Join-Path $LogDir "$stamp.log"
    $script:logPos = 0
    New-Item -ItemType File -Path $script:logFile -Force | Out-Null
    Write-Log "=== $label ===`r`n"

    $batPath = Join-Path $Tools $bat
    $cmdLine = "/c `"`"$batPath`" $arg > `"$($script:logFile)`" 2>&1`""
    try {
        if ($admin) {
            $script:job = Start-Process -FilePath "cmd.exe" -ArgumentList $cmdLine -Verb RunAs -WindowStyle Hidden -PassThru
        } else {
            $script:job = Start-Process -FilePath "cmd.exe" -ArgumentList $cmdLine -WorkingDirectory $Root -WindowStyle Hidden -PassThru
        }
    } catch {
        Write-Log "Could not start: $($_.Exception.Message)`r`n"
        return
    }
    Set-Busy $true "$label ..."
    $timer.Start()
}

# Steps that need you to type or click in a browser run in a normal console window.
function Start-Interactive([string]$label, [string]$bat) {
    Write-Log "=== $label ===`r`nA separate window opened - follow the steps there.`r`n`r`n"
    $batPath = Join-Path $Tools $bat
    Start-Process -FilePath "cmd.exe" -ArgumentList "/c `"`"$batPath`"`"" -WorkingDirectory $Root
}

# ---- Buttons (single column, like CompMan) ----------------------------------------------------
function New-Section([string]$text, [int]$y) {
    $l = New-Object System.Windows.Forms.Label
    $l.Text = $text
    $l.ForeColor = $cGlow
    $l.Font = New-Object System.Drawing.Font("Segoe UI", 9, [System.Drawing.FontStyle]::Bold)
    $l.AutoSize = $true
    $l.Location = New-Object System.Drawing.Point(20, $y)
    $form.Controls.Add($l)
}

function New-Button([string]$text, [int]$y, [scriptblock]$onClick, [bool]$primary = $false) {
    $b = New-Object System.Windows.Forms.Button
    $b.Text = $text
    $b.Size = New-Object System.Drawing.Size(250, 34)
    $b.Location = New-Object System.Drawing.Point(20, $y)
    $b.FlatStyle = "Flat"
    $b.FlatAppearance.BorderColor = $(if ($primary) { $cGlow } else { $cEdge })
    $b.FlatAppearance.MouseOverBackColor = $cPurple
    $b.FlatAppearance.MouseDownBackColor = $cDeep
    $b.BackColor = $(if ($primary) { $cDeep } else { $cPanel })
    $b.ForeColor = [System.Drawing.Color]::White
    $b.TextAlign = "MiddleLeft"
    $b.Padding = New-Object System.Windows.Forms.Padding(8, 0, 0, 0)
    $b.Cursor = [System.Windows.Forms.Cursors]::Hand
    $b.Add_Click($onClick)
    $form.Controls.Add($b)
    $script:buttons += $b
    return $b
}

function New-StatusLabel([int]$y, [int]$h = 20) {
    $l = New-Object System.Windows.Forms.Label
    $l.AutoSize = $false
    $l.Size = New-Object System.Drawing.Size(250, $h)
    $l.Location = New-Object System.Drawing.Point(20, $y)
    $l.Font = New-Object System.Drawing.Font("Segoe UI", 9, [System.Drawing.FontStyle]::Bold)
    $form.Controls.Add($l)
    return $l
}

$big = New-Button "BUILD EVERYTHING  (Windows + Mac)" 92 { Start-Step "BUILD EVERYTHING (Windows release + installer + Mac)" "build-all.bat" } $true
$big.Size = New-Object System.Drawing.Size(250, 46)
$big.Font = New-Object System.Drawing.Font("Segoe UI", 10.5, [System.Drawing.FontStyle]::Bold)
$big.TextAlign = "MiddleCenter"

New-Section "WINDOWS" 150
New-Button "Check tools"                          172 { Start-Step "Checking tools" "check-tools.bat" } | Out-Null
New-Button "Build DEV  (unlocked, free forever)"  210 { Start-Step "Building DEV (unlocked, no licensing)" "build-windows.bat" "dev" } $true | Out-Null
New-Button "Build RELEASE  (trial + license)"     248 { Start-Step "Building RELEASE (trial + OCR Audio license)" "build-windows.bat" "release" } $true | Out-Null
New-Button "Install VST3 into Windows"            286 { Start-Step "Installing NexGen" "install-windows.bat" "" $true } | Out-Null
New-Button "Build Windows installer (.exe)"       324 { Start-Step "Building Windows installer" "build-installer-windows.bat" } | Out-Null
New-Button "Clean build"                          362 { Start-Step "Cleaning" "build-windows.bat" "clean" } | Out-Null
New-Button "Open output folder"                   400 {
    $d = Join-Path $Root "dist"
    if (-not (Test-Path $d)) { New-Item -ItemType Directory -Path $d | Out-Null }
    Start-Process explorer.exe $d
} | Out-Null

# ---- Sound bank -------------------------------------------------------------------------------
# BankSource\A, BankSource\B, ... = banks A, B, C in the plugin. Each bank's subfolders are its categories.
New-Section "SOUND BANKS  (A, B, C ... COMPILED INTO THE PLUGIN)" 446
$bankStatus = New-StatusLabel 468 54
$BankSource = Join-Path $Root "BankSource"
$AudioExt = @("*.wav", "*.wave", "*.aif", "*.aiff", "*.flac")

function Test-HasAudio([string]$dir, [bool]$recurse) {
    if ($recurse) { return [bool](Get-ChildItem -LiteralPath $dir -Recurse -File -Include $AudioExt -ErrorAction SilentlyContinue | Select-Object -First 1) }
    return [bool](Get-ChildItem -LiteralPath $dir -File -ErrorAction SilentlyContinue | Where-Object { $_.Extension -match '^\.(wav|wave|aif|aiff|flac)$' } | Select-Object -First 1)
}

# A picked folder is either ONE bank (its subfolders are categories) or a folder of BANKS (each subfolder has categories)
function Get-BankFolders([string]$path) {
    if (Test-HasAudio $path $false) { return @($path) }
    $subs = @(Get-ChildItem -LiteralPath $path -Directory -ErrorAction SilentlyContinue | Where-Object { Test-HasAudio $_.FullName $true } | Sort-Object Name)
    if ($subs.Count -le 1) { return @($path) }
    $bankLike = @($subs | Where-Object { @(Get-ChildItem -LiteralPath $_.FullName -Directory -ErrorAction SilentlyContinue | Where-Object { Test-HasAudio $_.FullName $true }).Count -gt 0 }).Count
    if ($bankLike * 2 -gt $subs.Count) { return @($subs | ForEach-Object { $_.FullName }) }
    return @($path)
}

function Get-BankNames {
    $f = Join-Path $BankSource "banks.json"
    $h = [ordered]@{}
    if (Test-Path $f) { try { (Get-Content -Raw $f | ConvertFrom-Json).PSObject.Properties | ForEach-Object { $h[$_.Name] = [string]$_.Value } } catch { } }
    return $h
}

function Get-Banks {
    if (-not (Test-Path $BankSource)) { return @() }
    $names = Get-BankNames
    return @(Get-ChildItem -LiteralPath $BankSource -Directory | Where-Object { $_.Name -match '^[A-Z]$' } | Sort-Object Name | ForEach-Object {
        $n = @(Get-ChildItem -LiteralPath $_.FullName -Recurse -File -Include $AudioExt -ErrorAction SilentlyContinue).Count
        [pscustomobject]@{ Letter = $_.Name; Name = $(if ($names[$_.Name]) { $names[$_.Name] } else { $_.Name }); Count = $n }
    })
}

function Update-BankStatus {
    $banks = Get-Banks
    if ($banks.Count -gt 0) {
        $total = ($banks | Measure-Object -Property Count -Sum).Sum
        $bankStatus.Text = "$total sounds in $($banks.Count) bank(s):`r`n" + (($banks | ForEach-Object { "$($_.Letter) $($_.Name) ($($_.Count))" }) -join "   ")
        $bankStatus.ForeColor = $cGood
    } elseif ((Test-Path $BankSource) -and (Test-HasAudio $BankSource $true)) {
        $bankStatus.Text = "Old single-folder bank (works as bank A).`r`nAdd your folders again to get banks A, B, C..."
        $bankStatus.ForeColor = $cDim
    } else {
        $bankStatus.Text = "NO BANKS - builds will have no sounds"
        $bankStatus.ForeColor = $cBad
    }
}
Update-BankStatus

New-Button "Add bank folder(s)..." 528 {
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = "Pick a bank folder (its subfolders = categories like Bells, Keys, Bass) - or a folder that holds several banks. Each bank gets the next letter: A, B, C ..."
    $dlg.ShowNewFolderButton = $false
    if ($dlg.ShowDialog() -ne "OK") { return }

    if (-not (Test-Path $BankSource)) { New-Item -ItemType Directory -Path $BankSource | Out-Null }
    # An old single-folder bank (no letter folders) is replaced
    if (@(Get-Banks).Count -eq 0 -and (Test-HasAudio $BankSource $true)) {
        Get-ChildItem -LiteralPath $BankSource -Force | Where-Object { $_.Name -ne "banks.json" } | Remove-Item -Recurse -Force
        Write-Log "Removed the old single-folder bank - banks now go in BankSource\A, B, C ...`r`n"
    }

    $folders = Get-BankFolders $dlg.SelectedPath
    $used = @(Get-Banks | ForEach-Object { $_.Letter })
    $names = Get-BankNames
    $plan = @()
    foreach ($f in $folders) {
        # Re-adding the same folder updates its existing letter
        $letter = ($names.Keys | Where-Object { $names[$_] -eq (Split-Path $f -Leaf) } | Select-Object -First 1)
        if (-not $letter) {
            $letter = [string]([char[]](65..90) | Where-Object { $used -notcontains [string]$_ } | Select-Object -First 1)
            if (-not $letter) { Write-Log "[X] All 26 bank letters are used.`r`n"; break }
            $used += $letter
        }
        $names[$letter] = Split-Path $f -Leaf
        $plan += "$letter|$f"
    }
    if ($plan.Count -eq 0) { return }
    ($names | ConvertTo-Json) | Set-Content -Encoding UTF8 (Join-Path $BankSource "banks.json")
    $list = Join-Path $env:TEMP "nexgen-add-banks.txt"
    [System.IO.File]::WriteAllLines($list, [string[]]$plan, (New-Object System.Text.UTF8Encoding($false)))
    Write-Log (($plan | ForEach-Object { "  Bank " + $_.Replace("|", "  <-  ") }) -join "`r`n")
    Write-Log "`r`n"
    $script:afterJob = { Update-BankStatus }
    Start-Step "Adding sound bank(s)" "add-banks.bat" "`"$list`""
} $true | Out-Null

New-Button "Remove all banks" 566 {
    $ans = [System.Windows.Forms.MessageBox]::Show("Remove every bank from BankSource?`r`n(Your original folders are not touched.)", "Remove banks", "YesNo", "Warning")
    if ($ans -ne "Yes") { return }
    if (Test-Path $BankSource) { Get-ChildItem -LiteralPath $BankSource -Force | Remove-Item -Recurse -Force }
    Write-Log "All banks removed.`r`n"
    Update-BankStatus
} | Out-Null
New-Button "Compile banks now (check them)" 604 { Start-Step "Compiling the sound banks" "compile-bank.bat" } | Out-Null
New-Button "Export sound bank (.ngbank) to ship" 642 {
    Write-Log "The installers carry the plugins only. This makes the sound bank download that goes next to them:`r`n  dist\SoundBank\NexGen-SoundBank-<version>.ngbank  (same file for Mac and Windows)`r`nOn the Mac: install NexGen, open it, BANK > Install bank file.`r`n"
    $script:afterJob = { $d = Join-Path $Root "dist\SoundBank"; if (Test-Path $d) { Start-Process explorer.exe $d } }
    Start-Step "Exporting the sound bank" "export-bank.bat"
} | Out-Null

# ---- Mac (cloud) ------------------------------------------------------------------------------
# Same as the CompMan builder: "1. Connect GitHub" opens a window where you log in (browser or token) and pick
# the account. GitHub's own tool (gh) remembers the login. GitHub's Macs then build the universal Mac version.
Remove-Item Env:GH_TOKEN -ErrorAction SilentlyContinue      # always use the account you logged in with
Remove-Item Env:GITHUB_TOKEN -ErrorAction SilentlyContinue

New-Section "MAC  (UNIVERSAL: APPLE SILICON + INTEL - BUILT IN THE CLOUD)" 686
$ghStatus = New-StatusLabel 708

function Update-GitHubStatus {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
        $ghStatus.Text = "GitHub CLI missing - install it from cli.github.com"
        $ghStatus.ForeColor = $cBad
        return
    }
    $login = ""
    try {
        $env:GH_NO_UPDATE_NOTIFIER = "1"
        $login = (& gh api user --jq .login 2>$null | Select-Object -First 1)
    } catch { }
    if ($login) {
        $ghStatus.Text = "GitHub: $login  ->  $login/NexGen"
        $ghStatus.ForeColor = $cGood
    } else {
        $ghStatus.Text = "GitHub: not connected - click 1"
        $ghStatus.ForeColor = $cBad
    }
}
Update-GitHubStatus

# The connect window: when it closes, refresh the account shown here
$script:connectProc = $null
$connectTimer = New-Object System.Windows.Forms.Timer
$connectTimer.Interval = 1000
$connectTimer.Add_Tick({
    if ($script:connectProc -and $script:connectProc.HasExited) {
        $script:connectProc = $null
        $connectTimer.Stop()
        Update-GitHubStatus
        Write-Log "Connect window closed. $($ghStatus.Text)`r`n`r`n"
    }
})

New-Button "1. Connect GitHub (log in / switch account)" 730 {
    if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
        $ans = [System.Windows.Forms.MessageBox]::Show("The GitHub CLI (gh) isn't installed yet.`r`nOpen the download page? Install it, then close and reopen the builder.", "GitHub CLI needed", "YesNo", "Information")
        if ($ans -eq "Yes") { Start-Process "https://cli.github.com/" }
        return
    }
    if ($script:connectProc -and -not $script:connectProc.HasExited) { return }
    Write-Log "=== Connect GitHub ===`r`nA separate window opened - log in there (browser or token), it uploads the code + sound bank.`r`n`r`n"
    $batPath = Join-Path $Tools "cloud-setup.bat"
    $script:connectProc = Start-Process -FilePath "cmd.exe" -ArgumentList "/c `"`"$batPath`"`"" -WorkingDirectory $Root -PassThru
    $connectTimer.Start()
} $true | Out-Null
New-Button "2. Send to cloud and build"        768 {
    $ans = [System.Windows.Forms.MessageBox]::Show(
        "Which build? (Mac is always universal: Apple Silicon + Intel, plus Windows + installers)`r`n`r`nYES = RELEASE  (30-day trial + OCR Audio license - for customers)`r`nNO = DEV  (unlocked, free forever - for you)",
        "Cloud build", "YesNoCancel", "Question")
    if ($ans -eq "Yes")    { Start-Step "Cloud RELEASE build" "cloud-build.bat" "release" }
    elseif ($ans -eq "No") { Start-Step "Cloud DEV build" "cloud-build.bat" "dev" }
} $true | Out-Null
New-Button "3. Check cloud status"             806 { Start-Step "Checking cloud status" "cloud-status.bat" } | Out-Null
New-Button "4. Download builds + installers"  844 { Start-Step "Downloading cloud builds" "cloud-download.bat" } | Out-Null

# ---- Licensing (Base44) - shared with every OCR Audio plugin -----------------------------------
. (Join-Path $Tools "LicenseSetup.ps1")

New-Section "LICENSING  (BASE44)" 894
$licStatus = New-StatusLabel 916
$licMatch  = New-StatusLabel 936

function Update-LicStatus {
    $hs = Get-HeaderState
    if ($hs -match '^[0-9a-fA-F]+$') {
        $licStatus.Text = "ON - key " + (Get-HeaderFingerprint $script:HeaderFile) + " - trial + OCRA licenses"
        $licStatus.ForeColor = $cGood
    } else {
        $licStatus.Text = "OFF - builds are DEVELOPER BUILDS"
        $licStatus.ForeColor = $cBad
    }
    $m = Get-CompManMatch
    switch ($m.state) {
        "same"        { $licMatch.Text = "SAME KEY AS COMPMAN - one license for both"; $licMatch.ForeColor = $cGood }
        "different"   { $licMatch.Text = "DIFFERENT KEY THAN COMPMAN ($($m.theirs))";  $licMatch.ForeColor = $cBad }
        "compman-off" { $licMatch.Text = "CompMan's licensing isn't applied yet";       $licMatch.ForeColor = $cDim }
        default       { $licMatch.Text = "CompMan not linked - LICENSE SETUP > IMPORT";  $licMatch.ForeColor = $cDim }
    }
}
Update-LicStatus
New-Button "LICENSE SETUP  (keys, Base44 kit, test)" 958 { Show-LicenseSetup; Update-LicStatus } $true | Out-Null

$help = New-Object System.Windows.Forms.Label
$help.Text = "DEV builds never expire. RELEASE builds use the OCR Audio license - one key unlocks every OCR plugin."
$help.ForeColor = $cDim
$help.Size = New-Object System.Drawing.Size(250, 40)
$help.Location = New-Object System.Drawing.Point(20, 976)
$form.Controls.Add($help)

Write-Log "Welcome to the NexGen Builder.`r`n"
Write-Log "Project folder: $Root`r`n`r`n"
Write-Log "One click: BUILD EVERYTHING makes the Windows RELEASE plugin + Setup.exe and (once GitHub is connected) the Mac .pkg.`r`n"
Write-Log "First time? Click 'Check tools'. You need CMake, Git and Visual Studio Build Tools (C++), plus Inno Setup 6 for the installer.`r`n"
Write-Log "Then SOUND BANKS > Add bank folder(s) (each folder becomes bank A, B, C ...), Build DEV, Install VST3 into Windows.`r`n"
Write-Log "For Mac builds you also need the GitHub CLI (https://cli.github.com) and a free GitHub account.`r`n`r`n"
if ((Get-HeaderState) -notmatch '^[0-9a-fA-F]+$') {
    Write-Log "LICENSING IS OFF: every build is unlocked. Click LICENSE SETUP, then IMPORT SETTINGS FROM COMPMAN + APPLY TO NEXGEN,`r`n"
    Write-Log "so NexGen uses the same OCR Audio key as CompMan (one license unlocks both).`r`n`r`n"
}

$form.Add_FormClosing({ $timer.Stop(); $connectTimer.Stop() })
[void]$form.ShowDialog()
