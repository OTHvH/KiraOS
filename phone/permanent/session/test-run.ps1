# test-run.ps1 - tries on the real phone everything that the permanent version needs,
# without writing to the phone's own storage. Neither this script nor rehearse.bin
# has a command for erasing or writing the storage.
#
# It reads the storage, saves a new backup on this PC, compares it with the first one, asks the storage chip for its number
# and starts the phone with our small starter in temporary memory. The starter then reads
# the file KIRA from the memory card, just as in the permanent version. Taking the
# battery out undoes everything.
#
# The results name only yes, no and the numbers of the chip, nothing from the phone.
# The backup stays in phone-backup on this PC and is never sent anywhere.
# Made for this one phone (J072F, MT6260). Do not use it on another phone.

param(
    [int]$WaitSeconds = 600,
    [string]$BackupDir = '',
    [string]$Port = '',
    [string]$TestCard = '',     # only for the simulator
    [string]$TestKeys = ''      # only for the simulator
)

$ErrorActionPreference = 'Stop'
$script:sp = $null
$UsbKey = 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB'
$LoadAddress = '70008000'
$FirmwareEnd = 0x367344         # the phone's software ends here
$PrivateStart = 0x3A0000        # the phone's own data starts here
$FirmwareSum = '015CF69FCE805D31B9AC19FA4E5561EE6BE082C39B5AC5B2FFF5188108667390'

$ResultDir = Join-Path $PSScriptRoot 'results'
[void](New-Item -ItemType Directory -Force $ResultDir)
$LogFile = Join-Path $ResultDir ('test-run-{0}.txt' -f (Get-Date -Format 'yyyyMMdd-HHmmss'))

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

# ---- Checks that only read ---------------------------------------------------

function Read-Block([int]$addr, [int]$size) {
    Send-Echo 'D1'; Send-Echo ('{0:X8}' -f $addr); Send-Echo ('{0:X8}' -f ($size / 4))
    Assert-Status
    $d = Read-Bytes $size
    Assert-Status
    for ($i = 0; $i -lt $size; $i += 4) { [Array]::Reverse($d, $i, 4) }
    return ,$d
}

# Makes the storage readable at address 0. This is a switch in the chip, not storage.
function Show-Storage {
    Send-Echo 'D1'; Send-Echo 'A0510000'; Send-Echo '00000001'
    Assert-Status; $b = Read-Bytes 4; Assert-Status
    if (($b[3] -band 2) -eq 0) {
        $b[3] = $b[3] -bor 2
        Send-Echo 'D4'; Send-Echo 'A0510000'; Send-Echo '00000001'
        Assert-Status; Send-Echo (($b | ForEach-Object { '{0:X2}' -f $_ }) -join ''); Assert-Status
    }
}

function Get-Sum([byte[]]$b, [int]$from, [int]$size) {
    $sha = [Security.Cryptography.SHA256]::Create()
    return [BitConverter]::ToString($sha.ComputeHash($b, $from, $size)).Replace('-', '')
}

$script:good = $true
function Tell([bool]$ok, [string]$yes, [string]$no) {
    if ($ok) { Say "  YES  $yes" 'Green' } else { Say "  NO   $no" 'Red'; $script:good = $false }
}

function Find-Backup {
    $dirs = @($BackupDir)
    $up = $PSScriptRoot
    for ($i = 0; $i -lt 4 -and $up; $i++) { $dirs += (Join-Path $up 'phone-backup'); $up = Split-Path $up }
    foreach ($d in $dirs) {
        if ($d -and (Test-Path $d)) {
            $script:BackupFolder = $d
            $f = @(Get-ChildItem $d -Filter 'phone-*-copy*.bin' | Where-Object { $_.Length -ge 4MB } | Sort-Object Name)
            if ($f.Count) { return $f }
        }
    }
    return @()
}

# ---- Main ---------------------------------------------------------------------

$code = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'rehearse.bin'))
$system = Join-Path (Join-Path $PSScriptRoot 'card') 'KIRA'

Write-Host ''
Write-Host 'TEST RUN: EVERYTHING EXCEPT THE WRITING' -ForegroundColor Cyan
Write-Host 'Our part writes nothing to the phone''s own storage. Taking the battery out undoes it.'
Write-Host ''
Write-Host 'THE BACKUP ON THIS PC' -ForegroundColor Cyan
$files = @(Find-Backup)
if (-not $files.Count) { Say 'The backup was not found, so nothing was started.' 'Red'; exit 1 }
$backup = [IO.File]::ReadAllBytes($files[0].FullName)      # the first one, made before our own system
Tell ((Get-Sum $backup 0 $FirmwareEnd) -eq $FirmwareSum) 'The backup holds exactly the phone software that we tested with.' 'The backup holds another phone software than the one we tested with.'
if ($files.Count -gt 1) {
    $o = [IO.File]::ReadAllBytes($files[1].FullName)
    Tell ($o.Length -eq $backup.Length -and (Get-Sum $o 0 $o.Length) -eq (Get-Sum $backup 0 $backup.Length)) 'The two copies are the same.' 'The two copies are not the same.'
}

Write-Host ''
Write-Host 'THE MEMORY CARD' -ForegroundColor Cyan
Write-Host '  Start the phone normally, plug the cable in, and choose MASS STORAGE on the phone.'
Write-Host '  One small file, KIRA, is added to the card.'
while ($true) {
    $d = Find-CardDrive
    if (-not $d) { Start-Sleep -Milliseconds 500; continue }
    $apps = Join-Path $d.Root 'APPS'
    if (-not (Test-Path (Join-Path $apps 'HOME.APP'))) { Start-Sleep -Milliseconds 500; continue }
    $to = Join-Path $d.Root 'KIRA'
    Copy-Item $system $to -Force
    if ((Get-FileHash $system).Hash -ne (Get-FileHash $to).Hash) { Say 'The file did not arrive correctly. I try again.' 'Red'; continue }
    Say 'KIRA is on the card.' 'Green'
    Remove-Card $d.Root
    break
}

Write-Host ''
Write-Host 'NOW THE PHONE' -ForegroundColor Cyan
Write-Host '1. Unplug the cable and switch the phone off with the red key.'
Write-Host '2. Plug the cable in. My phone needs no key; if yours does, hold it.'
Write-Host '3. Leave the cable alone until this window says CONNECTED.'
if (-not (Open-Phone $WaitSeconds)) { Say 'RESULT: no connection.' 'Yellow'; exit 1 }

$result = 0
try {
    $script:sp.ReadTimeout = 5000
    $hw = Read-Info '80000008'
    if ($hw -ne 0x6260) { throw ('This is chip {0:X4}, not the MT6260 this was made for.' -f $hw) }
    Disable-Watchdog
    Show-Storage
    Say 'CONNECTED. Leave the cable alone.' 'Green'
    $all = 4MB
    $now = New-Object byte[] $all
    Say 'Reading the whole phone for a new backup. This takes a few minutes.'
    for ($o = 0; $o -lt $all; $o += 1024) {
        [Array]::Copy((Read-Block $o 1024), 0, $now, $o, 1024)
        if (($o % 65536) -eq 0) { Write-Progress -Activity 'Reading the whole phone' -PercentComplete (100 * $o / $all) }
    }
    # The part with the phone's own data is in no other backup, so it is read twice.
    $again = New-Object byte[] ($all - $PrivateStart)
    for ($o = 0; $o -lt $again.Length; $o += 1024) {
        [Array]::Copy((Read-Block ($PrivateStart + $o) 1024), 0, $again, $o, 1024)
        if (($o % 65536) -eq 0) { Write-Progress -Activity 'Reading the phone''s own data a second time' -PercentComplete (100 * $o / $again.Length) }
    }
    Write-Progress -Activity 'Reading' -Completed
    $sure = (Get-Sum $now $PrivateStart $again.Length) -eq (Get-Sum $again 0 $again.Length)
    Tell $sure 'Reading twice gave the same.' 'Reading twice gave a difference, so no new backup was saved.'
    if ($sure) {
        $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
        foreach ($n in 1, 2) {
            $name = Join-Path $script:BackupFolder ('phone-{0}-copy{1}.bin' -f $stamp, $n)
            [IO.File]::WriteAllBytes($name, $now)
            $check = [IO.File]::ReadAllBytes($name)
            if ($check.Length -ne $all -or (Get-Sum $check 0 $all) -ne (Get-Sum $now 0 $all)) { $sure = $false }
        }
        Tell $sure 'The new backup is saved twice in phone-backup on this PC.' 'The new backup could not be saved correctly.'
    }
    Tell ((Get-Sum $now 0 $PrivateStart) -eq (Get-Sum $backup 0 $PrivateStart)) 'The phone''s software is still the same as in the first backup.' 'The phone''s software differs from the first backup.'

    Send-Program $code
    Start-Sleep -Milliseconds 100
    Send-Bytes ([byte[]]@(72))
    if ([Text.Encoding]::ASCII.GetString((Read-Bytes 4)) -ne 'NK07') { throw 'The program did not answer as expected.' }
    Send-Bytes ([byte[]]@(73))
    $id = Read-Bytes 6
    Say ('  Storage chip: {0:X2} {1:X2} {2:X2}, status {3:X2} {4:X2} {5:X2}' -f $id[0], $id[1], $id[2], $id[3], $id[4], $id[5])
    Tell ($id[2] -eq 0x16 -or $id[2] -eq 0x36) 'The storage chip has 4 MB, as expected.' 'The storage chip is not one of the kind we expect.'
    Tell (($id[3] -band 0xFC) -eq 0) 'The storage chip is not locked against writing.' 'The storage chip has a lock, or a setting that we have to look up first.'

    if (-not $script:good) { throw 'Something is not as expected, so the phone was not started. Send me the result.' }
    Send-Bytes ([byte[]]@(71))
    Say 'Now HOLD THE RED KEY until the phone''s start picture appears.' 'Green'
    $script:sp.ReadTimeout = 1000
    $end = (Get-Date).AddMinutes(10)
    while ($true) {
        try { if ((Read-Bytes 1)[0] -eq 75) { break } } catch [TimeoutException] { }
        if ((Get-Date) -gt $end) { throw 'The red key was not seen.' }
    }
    Close-Phone
    Say 'The red key is seen. The phone is starting.' 'Green'
    $a = Wait-PcKey "What does the phone do after a minute? Press a number on the PC:`n  1 = our menu runs (Welcome back, Kira)`n  2 = it started, but with the old menu`n  3 = something else" @('1','2','3')
    Say ('RESULT: ' + @('', 'ALL GOOD, OUR MENU RUNS FROM THE CARD', 'old menu', 'something else')[[int]$a]) $(if ($a -eq '1') { 'Green' } else { 'Yellow' })
    if ($a -ne '1') { $result = 4 }
} catch {
    Say "Stopped: $($_.Exception.Message)" 'Red'
    $result = 4
} finally { Close-Phone }
Write-Host "The result is saved in $LogFile"
exit $result
