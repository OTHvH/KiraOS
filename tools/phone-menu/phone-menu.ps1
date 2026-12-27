# phone-menu.ps1 - starts the phone's own software from the PC, with our menu in it.
#
# Our part writes nothing to the phone's own storage. The phone's own software saves its
# calls and settings there, as on every day. The program (start.bin) goes into
# the chip's temporary memory. It starts the phone's software from the phone's own
# storage, the way the phone does it by itself, and puts our menu system into a free
# part of the memory. Switching the phone off undoes everything.
#
# From the PC, only the folder APPS on the memory card is added or brought up to date.
#
# start.bin was made for this one phone (J072F, MT6260, JD9853 screen). Do not use it
# on another phone.

# -Auto (used by START NOKIA.cmd) asks nothing: it starts the internet program, copies to
# the card only when something in the folder card is new, and then waits for the phone.

param(
    [switch]$Auto,
    [int]$WaitSeconds = 180,
    [string]$Port = '',
    [string]$TestCard = '',     # only for the simulator: a folder that stands in for the card
    [string]$TestKeys = ''      # only for the simulator: a file that stands in for the PC keyboard
)

$ErrorActionPreference = 'Stop'
$script:sp = $null
$UsbKey = 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB'
$LoadAddress = '70008000'

$ResultDir = Join-Path $PSScriptRoot 'results'
[void](New-Item -ItemType Directory -Force $ResultDir)
$LogFile = Join-Path $ResultDir ('menu-{0}.txt' -f (Get-Date -Format 'yyyyMMdd-HHmmss'))
$CardFolder = Join-Path (Join-Path $PSScriptRoot 'card') 'APPS'
$CardDone = Join-Path $PSScriptRoot 'card-done.txt'     # what was copied to the card last
$SaveBlocks = 576
$OldPictures = 'MORNING.BMP', 'NIGHT.BMP', 'SUNSET.BMP'

function Write-Log([string]$text) {
    Add-Content -Path $LogFile -Value ('{0} {1}' -f (Get-Date -Format 'HH:mm:ss.fff'), $text) -Encoding ASCII
}

function Say([string]$text, [string]$color = 'Gray') {
    Write-Host $text -ForegroundColor $color
    Write-Log $text
}

# The key pressed on the PC keyboard as one letter ('ENTER' for Enter), or ''.
function Get-PcKey {
    $k = ''
    if ($TestKeys) {
        if (Test-Path $TestKeys) {
            $k = ([string](Get-Content $TestKeys)).Trim().ToUpper()
            Remove-Item $TestKeys
        }
    } elseif ([Console]::KeyAvailable) {
        $i = [Console]::ReadKey($true)
        if ($i.Key -eq 'Enter') { $k = 'ENTER' }
        elseif ($i.Key -eq 'Backspace') { $k = 'B' }
        else { $k = ([string]$i.KeyChar).ToUpper() }
    }
    if ($k) { Write-Log "PC KEY $k" }
    return $k
}

# Waits for one of the given PC keys.
function Wait-PcKey([string]$text, [string[]]$allowed) {
    Write-Host $text -ForegroundColor Cyan
    Write-Log "ASK $text"
    if (-not $TestKeys) { while ([Console]::KeyAvailable) { [void][Console]::ReadKey($true) } }
    while ($true) {
        $k = Get-PcKey
        if ($k -and $allowed -contains $k) { return $k }
        Start-Sleep -Milliseconds 50
    }
}

# ---- USB port ---------------------------------------------------------------

function Get-BootPortNames {
    $names = @()
    foreach ($k in @(Get-ChildItem "$UsbKey\VID_0E8D&PID_0003*" -ErrorAction SilentlyContinue)) {
        foreach ($inst in @(Get-ChildItem $k.PSPath -ErrorAction SilentlyContinue)) {
            $p = Get-ItemProperty (Join-Path $inst.PSPath 'Device Parameters') -ErrorAction SilentlyContinue
            if ($p -and $p.PortName) { $names += $p.PortName }
        }
    }
    return $names
}

function Send-Bytes([byte[]]$b) { $script:sp.Write($b, 0, $b.Length) }

function Read-Bytes([int]$n) {
    $buf = New-Object byte[] $n
    $got = 0
    while ($got -lt $n) { $got += $script:sp.Read($buf, $got, $n - $got) }
    return ,$buf
}

# Addresses are written as hex text, because Windows PowerShell reads a
# literal such as 0xA0000000 as a negative number.
function Get-BE([string]$hex) {
    $b = New-Object byte[] ($hex.Length / 2)
    for ($i = 0; $i -lt $b.Length; $i++) { $b[$i] = [Convert]::ToByte($hex.Substring(2 * $i, 2), 16) }
    return ,$b
}

# ---- The chip's own boot mode -----------------------------------------------

function Connect-Phone {
    $hs = [byte[]]@(0xA0, 0x0A, 0x50, 0x05)
    for ($i = 0; $i -lt 4; $i++) {
        Send-Bytes ([byte[]]@($hs[$i]))
        $r = (Read-Bytes 1)[0]
        if ($i -eq 0 -and $r -eq $hs[0]) { return }
        if (($r -bxor $hs[$i]) -ne 0xFF) { throw 'The phone gave an unexpected answer.' }
    }
}

function Send-Echo([string]$hex) {
    $b = Get-BE $hex
    Send-Bytes $b
    $r = Read-Bytes $b.Length
    for ($i = 0; $i -lt $b.Length; $i++) {
        if ($r[$i] -ne $b[$i]) { throw 'The phone gave an unexpected answer.' }
    }
}

function Read-U16 { $r = Read-Bytes 2; return [int]$r[0] * 256 + [int]$r[1] }

function Assert-Status {
    $s = Read-U16
    if ($s -ge 0xff) { throw ('The phone refused the command (status 0x{0:X4}).' -f $s) }
}

function Read-Info([string]$addr) {
    Send-Echo 'A2'; Send-Echo $addr; Send-Echo '00000001'
    return Read-U16
}

function Disable-Watchdog {
    Send-Echo 'D2'; Send-Echo 'A0030000'; Send-Echo '00000001'
    Assert-Status; Send-Echo '2200'; Assert-Status
}

function Send-Program([byte[]]$code) {
    # Upload to temporary memory, with the checksum the chip expects back.
    $size = '{0:X8}' -f $code.Length
    Send-Echo 'D7'; Send-Echo $LoadAddress; Send-Echo $size; Send-Echo '00000000'
    Assert-Status
    $sum = 0
    for ($i = 0; $i -lt $code.Length; $i += 2) { $sum = $sum -bxor ([int]$code[$i] + 256 * [int]$code[$i + 1]) }
    for ($i = 0; $i -lt $code.Length; $i += 64) { $script:sp.Write($code, $i, [Math]::Min(64, $code.Length - $i)) }
    $got = Read-U16
    Assert-Status
    if ($got -ne $sum) { Write-Log ('chip checksum {0:X4}, expected {1:X4}' -f $got, $sum) }

    # Read it back and compare every byte before starting it.
    Send-Echo 'D1'; Send-Echo $LoadAddress; Send-Echo ('{0:X8}' -f ($code.Length / 4))
    Assert-Status
    $back = Read-Bytes $code.Length
    Assert-Status
    for ($i = 0; $i -lt $back.Length; $i += 4) { [Array]::Reverse($back, $i, 4) }
    if ([Convert]::ToBase64String($back) -ne [Convert]::ToBase64String($code)) { throw 'The program did not arrive correctly, so it was not started.' }

    Send-Echo 'D5'; Send-Echo $LoadAddress
    Assert-Status
}

function Close-Phone {
    if ($script:sp) { try { $script:sp.Dispose() } catch { } }
    $script:sp = $null
}

function Open-Phone([int]$seconds) {
    $end = (Get-Date).AddSeconds($seconds)
    $lastError = ''
    while ((Get-Date) -lt $end) {
        if ($Port) { $try = @($Port) }
        else {
            $live = [IO.Ports.SerialPort]::GetPortNames()
            $try = @(Get-BootPortNames | Where-Object { $live -contains $_ } | Select-Object -Unique)
        }
        foreach ($name in $try) {
            try {
                $script:sp = New-Object IO.Ports.SerialPort $name, 115200
                $script:sp.ReadTimeout = 1000
                $script:sp.WriteTimeout = 1000
                $script:sp.Open()
                # The port vanishes when the chip restarts. Without this, Windows
                # PowerShell can crash when it cleans up such a port.
                [GC]::SuppressFinalize($script:sp.BaseStream)
                Connect-Phone
                return $true
            } catch {
                $lastError = $_.Exception.Message
                Close-Phone
            }
        }
        Start-Sleep -Milliseconds 50
    }
    Write-Log "no connection: $lastError"
    return $false
}

# ---- Memory card ---------------------------------------------------------------

function Find-CardDrive {
    if ($TestCard) { return @{ Root = $TestCard; Text = $TestCard } }
    $found = @([IO.DriveInfo]::GetDrives() | Where-Object {
        $_.IsReady -and $_.DriveFormat -eq 'FAT32' -and $_.TotalSize -gt 1GB -and
        ($_.DriveType -eq 'Removable' -or $_.VolumeLabel -eq 'NOKIA') })
    $named = @($found | Where-Object { $_.VolumeLabel -eq 'NOKIA' })
    if ($named.Count -eq 1) { $found = $named }
    if ($found.Count -ne 1) { Write-Log "possible card drives: $($found.Count)"; return $null }
    $d = $found[0]
    return @{ Root = $d.RootDirectory.FullName; Text = ('{0} {1}, {2:N0} GB' -f $d.Name, $d.VolumeLabel, ($d.TotalSize / 1GB)) }
}

# The files that go on the card
function Get-CardFiles {
    return @(Get-ChildItem $CardFolder -Recurse | Where-Object { -not $_.PSIsContainer -and $_.Name -ne 'VOICE.APP' -and $OldPictures -notcontains $_.Name })
}

# One number for all of them: it changes when a file is new, gone or different.
function Get-CardState {
    $lines = @(Get-CardFiles | ForEach-Object { $_.FullName.Substring($CardFolder.Length + 1).Replace('\', '/').ToUpperInvariant() + ' ' + (Get-FileHash $_.FullName).Hash })
    [Array]::Sort($lines, [StringComparer]::Ordinal)
    $sha = [Security.Cryptography.SHA256]::Create()
    return [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($lines -join "`n"))).Replace('-', '')
}

# Adds the folder APPS to the card, or brings it up to date. Books, manga and other
# files that are already there stay as they are.
function Copy-ToCard([string]$root) {
    $files = Get-CardFiles
    $size = ($files | Measure-Object Length -Sum).Sum / 1MB
    Write-Host ('  Copying up to {0:N0} MB. This can take a few minutes the first time.' -f $size)
    $n = 0; $new = 0
    foreach ($f in $files) {
        $to = Join-Path (Join-Path $root 'APPS') $f.FullName.Substring($CardFolder.Length + 1)
        $n++
        $there = Get-Item $to -ErrorAction SilentlyContinue
        if ($there -and $f.Name -eq 'SAVES.GBS') { continue }      # the saved Game Boy games stay
        if ($there -and $there.Length -eq $f.Length -and [Math]::Abs(($there.LastWriteTime - $f.LastWriteTime).TotalSeconds) -le 3) { continue }
        [void](New-Item -ItemType Directory -Force (Split-Path $to))
        Write-Host "    $($f.Name)"
        Copy-Item $f.FullName $to -Force
        if ((Get-FileHash $f.FullName).Hash -ne (Get-FileHash $to).Hash) { throw "$($f.Name) did not arrive correctly on the card." }
        $new++
    }
    # Our own reader from version 5; Books took its place.
    Remove-Item (Join-Path (Join-Path $root 'APPS') 'READER.APP') -ErrorAction SilentlyContinue
    # Photos shows the pictures of the card from version 8 on, not our three drawn ones.
    foreach ($gone in $OldPictures) {
        Remove-Item (Join-Path (Join-Path (Join-Path $root 'APPS') 'PHOTOS') $gone) -ErrorAction SilentlyContinue
    }
    # Speaking is part of Notes from version 7 on.
    Remove-Item (Join-Path (Join-Path $root 'APPS') 'VOICE.APP') -ErrorAction SilentlyContinue
    Add-SaveFile (Join-Path $root 'APPS')
    Say "$n files are in the folder APPS on the card, $new of them new." 'Green'
    Set-Content $CardDone (Get-CardState) -Encoding ASCII
}

# The one file the phone may write in: blocks of 512 bytes, each with a mark and its
# number. Blocks from before stay, because your levels and notes are in them.
function Add-SaveFile([string]$folder) {
    $file = Join-Path $folder 'SAVES.SAV'
    $b = New-Object byte[] ($SaveBlocks * 512)
    $had = 0
    if (Test-Path $file) {
        $old = [IO.File]::ReadAllBytes($file)
        $had = $old.Length
        [Array]::Copy($old, $b, [Math]::Min($old.Length, $b.Length))
    }
    $made = 0
    for ($i = 0; $i -lt $SaveBlocks; $i++) {
        $o = 512 * $i
        if ([Text.Encoding]::ASCII.GetString($b, $o, 4) -ceq 'NKSV' -and [BitConverter]::ToUInt32($b, $o + 4) -eq $i) { continue }
        [Array]::Clear($b, $o, 512)
        [Array]::Copy([byte[]]@(78, 75, 83, 86, ($i -band 255), ($i -shr 8)), 0, $b, $o, 6)
        $made++
    }
    if ($made -or $had -ne $b.Length) {
        [IO.File]::WriteAllBytes($file, $b)
        Say "Save file: $($SaveBlocks - $made) blocks kept, $made new."
    } else { Say 'Your saved levels and notes stay as they are.' }
}

function Invoke-CardStep {
    Write-Host ''
    Write-Host 'STEP 1: PUT THE NEW FILES ON THE MEMORY CARD' -ForegroundColor Cyan
    Write-Host '  Start the phone normally, plug the cable in, and choose MASS STORAGE on the phone.'
    Write-Host '  This only changes the folder APPS. Your own files on the card stay as they are.'
    while ($true) {
        $a = Wait-PcKey 'Press ENTER when Windows shows the card, or S to skip (apps are already on it).' @('ENTER','S')
        if ($a -eq 'S') { Say 'Skipped.'; return }
        $d = Find-CardDrive
        if (-not $d) {
            Say 'I do not see exactly one FAT32 memory card. Wait a few seconds and press ENTER again,' 'Yellow'
            Say "or copy this folder to the card yourself and press S: $CardFolder" 'Yellow'
            continue
        }
        if ((Wait-PcKey "Is this the phone's memory card: $($d.Text) ?  Press Y or N." @('Y','N')) -eq 'N') { continue }
        try { Copy-ToCard $d.Root } catch { Say "Copying did not work: $($_.Exception.Message)" 'Red'; continue }
        Write-Host '  In Windows, click "Eject" for this drive, then unplug the cable.' -ForegroundColor Yellow
        return
    }
}

# The card step without questions. The card is ours when our menu is on it already.
function Invoke-CardAuto {
    if ((Test-Path $CardDone) -and ([string](Get-Content $CardDone)).Trim() -eq (Get-CardState)) {
        Say 'The memory card has everything already.' 'Green'
        return
    }
    Write-Host ''
    Write-Host 'THERE ARE NEW FILES FOR THE MEMORY CARD' -ForegroundColor Cyan
    Write-Host '  Start the phone normally, plug the cable in, and choose MASS STORAGE on the phone.'
    Write-Host '  The copying starts by itself. Or press S to do this another time.'
    $other = ''
    while ($true) {
        if ((Get-PcKey) -eq 'S') { Say 'The card is for another time.' 'Yellow'; return }
        $d = Find-CardDrive
        if (-not $d) { $other = ''; Start-Sleep -Milliseconds 500; continue }
        if (-not (Test-Path (Join-Path (Join-Path $d.Root 'APPS') 'HOME.APP'))) {
            if ($other -eq $d.Text) { Start-Sleep -Milliseconds 500; continue }
            $other = $d.Text
            if ((Wait-PcKey "Is this the phone's memory card: $($d.Text) ?  Press Y or N." @('Y','N')) -eq 'N') { continue }
        }
        Say "Memory card: $($d.Text)"
        try { Copy-ToCard $d.Root } catch { Say "Copying did not work: $($_.Exception.Message) I try again." 'Red'; Start-Sleep -Seconds 3; continue }
        Remove-Card $d.Root
        return
    }
}

# "Eject" in Windows, so that nothing is still being written when the cable goes out
function Remove-Card([string]$root) {
    if ($TestCard) { return }
    try {
        (New-Object -ComObject Shell.Application).NameSpace(17).ParseName($root).InvokeVerb('Eject')
        for ($i = 0; $i -lt 20; $i++) {
            Start-Sleep -Milliseconds 500
            if (-not (Test-Path $root)) { Say 'The card is ready. You can unplug the cable.' 'Green'; return }
        }
    } catch { Write-Log "eject: $($_.Exception.Message)" }
    Say 'In Windows, click "Eject" for this drive, then unplug the cable.' 'Yellow'
}

# The internet program has its own window and stays open. One at a time.
function Start-Internet {
    $home1 = Split-Path $PSScriptRoot
    $dir = @((Join-Path $home1 'internet'), (Join-Path (Split-Path $home1) 'internet')) | Where-Object { Test-Path (Join-Path $_ 'START.cmd') } | Select-Object -First 1
    if (-not $dir) { Say 'The folder internet was not found, so only the menu starts.' 'Yellow'; return }
    $there = $null
    try { $there = [Threading.Mutex]::OpenExisting('NokiaInternet') } catch { }
    if ($there) { $there.Dispose(); Say 'The internet program is open already.' 'Green'; return }
    try {
        Start-Process -FilePath (Join-Path $dir 'START.cmd') -WorkingDirectory $dir -WindowStyle Minimized
        Say 'The internet program is open, as a small window in the taskbar. Leave it open.' 'Green'
    } catch { Say "The internet program did not start: $($_.Exception.Message)" 'Yellow' }
}

# ---- Main -------------------------------------------------------------------

$code = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'start.bin'))

# Without its battery the phone forgets the time. So this computer's time goes along:
# start.bin has a place for it, behind the letters NKPCTIM.
function Set-ProgramClock([byte[]]$b) {
    $at = [Text.Encoding]::GetEncoding(28591).GetString($b).IndexOf('NKPCTIM' + [char]0, [StringComparison]::Ordinal)
    if ($at -lt 0) { Write-Log 'no place for the time in start.bin'; return }
    $t = Get-Date
    $v = @(($t.Year - 2000), $t.Month, $t.Day, $t.Hour, $t.Minute, $t.Second)
    for ($i = 0; $i -lt 6; $i++) { $b[$at + 8 + $i] = [byte]$v[$i] }
    Say ('The phone gets the time of this computer: {0:yyyy-MM-dd HH:mm}' -f $t)
}

if ($Auto) {
    if (-not $PSBoundParameters.ContainsKey('WaitSeconds')) { $WaitSeconds = 900 }
    Start-Internet
    Invoke-CardAuto
} else {
    Write-Host ''
    Write-Host 'OUR MENU INSIDE THE PHONE (version 9.1)' -ForegroundColor Cyan
    Write-Host 'Our part writes nothing to the phone''s own storage. Switching the phone off removes it.'
    Write-Host 'The phone''s own software saves its calls and settings, as it does every day.'
    Write-Host ''
    Write-Host 'What can go wrong:' -ForegroundColor Yellow
    Write-Host ' - Most likely: a black or frozen screen. Battery out for 10 seconds fixes that.'
    Write-Host ' - The phone runs for real this time: calls, messages and pictures you make or delete'
    Write-Host '   during the test are really made or deleted.'
    Write-Host ' - Unlikely: a problem with the memory card. Keep a copy of what you want to keep.'
    Write-Host ' - If the phone gets hot or smells: unplug it and take the battery out at once.'
    Write-Host ''
    if ((Wait-PcKey 'Press ENTER to go on, or Q to stop.' @('ENTER','Q')) -eq 'Q') { Say 'Nothing was done.'; exit 0 }

    Invoke-CardStep
}

Write-Host ''
Write-Host $(if ($Auto) { 'NOW THE PHONE' } else { 'STEP 2: START THE PHONE WITH OUR MENU' }) -ForegroundColor Cyan
if ($Auto) { Write-Host 'If our menu is on the phone already, you can close this window.' }
Write-Host '1. Unplug the cable and switch the phone off with the red key.'
Write-Host '   Take the battery out only if the phone does not react or does not connect.'
Write-Host '   Memory card and SIM in the phone.'
Write-Host '2. Plug the cable in. My phone needs no key; if yours does, hold it.'
Write-Host '3. Leave the cable alone until this window says CONNECTED.'
Write-Host "Waiting up to $WaitSeconds seconds..."

if (-not (Open-Phone $WaitSeconds)) {
    Say 'RESULT: no connection.' 'Yellow'
    exit 1
}

$result = 0
try {
    $script:sp.ReadTimeout = 5000
    $hw = Read-Info '80000008'
    if ($hw -ne 0x6260) { throw ('This is chip {0:X4}, not the MT6260 this was made for.' -f $hw) }
    Disable-Watchdog
    Set-ProgramClock $code
    Send-Program $code
    Start-Sleep -Milliseconds 100
    Send-Bytes ([byte[]]@(72))
    if ([Text.Encoding]::ASCII.GetString((Read-Bytes 4)) -ne 'NK06') { throw 'The program did not answer as expected.' }
    Send-Bytes ([byte[]]@(71))
    Say 'CONNECTED.' 'Green'
    Say 'Then HOLD THE RED KEY until the phone''s start picture appears. Take your time.' 'Green'
    $script:sp.ReadTimeout = 1000
    $end = (Get-Date).AddMinutes(10)
    while ($true) {
        try { if ((Read-Bytes 1)[0] -eq 75) { break } } catch [TimeoutException] { }
        if ((Get-Date) -gt $end) { throw 'The red key was not seen.' }
    }
    Close-Phone
    Say 'The red key is seen. The phone is starting. Let go when you see its picture.' 'Green'
    Write-Host ''
    Write-Host 'If the phone asks about USB, choose CHARGING (not mass storage), or unplug the cable.'
    Write-Host 'From now on the cable is not needed. The menu stays until the phone is switched off.'
    Write-Host ''
    if ($Auto) {
        Say 'DONE. Our menu comes in up to one minute.' 'Green'
        Write-Host 'If it does not come, take the battery out for 10 seconds and open this file again.'
    } else {
        Write-Host 'Wait up to one minute.' -ForegroundColor Cyan
        $a = Wait-PcKey "What does the phone do? Press a number on the PC:`n  1 = it started, and the middle key opens our menu`n  2 = it started, but the middle key opens the old menu`n  3 = both screens are lit, but nothing else`n  4 = only the big screen is lit, and it stays that way`n  5 = the big screen blinks`n  6 = it is dark, or shows only a battery" @('1','2','3','4','5','6')
        $said = @('', 'OUR MENU RUNS', 'old menu', 'stopped after step 2', 'stopped after step 1', 'memory', 'dark or charging')[[int]$a]
        if ($a -eq '1') { Say "RESULT: $said" 'Green' } else { Say "RESULT: $said" 'Yellow'; $result = 4 }
    }
} catch {
    Say "Stopped: $($_.Exception.Message)" 'Red'
    $result = 4
} finally {
    Close-Phone
}
Write-Host ''
Write-Host 'To go back to the phone as it was: switch it off and on, or take the battery out.'
Write-Host "The result is saved in $LogFile"
exit $result
