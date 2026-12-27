# change.ps1 - puts our small starter into the phone's own storage, or takes it out again.
# Run test-run.ps1 first, and only go on when all of it is green. -Restore is the way back.
# Next to it belong write.bin and block-5000.bin, made by build.py from your own backup, and
# their SHA-256 below. They are not in this repository.
#
# It writes one block of 4 KB and nothing else: 5000, the first piece of the phone's main
# software. 175 bytes in it change: the starter stands in the room of two names from the
# factory, and one address calls it. write.bin refuses every other place. The block is on
# the phone completely, and checked, before anything is erased, and is read back afterwards.
#
# RESTORE ORIGINAL puts the block back from the first backup, whatever is there now.
#
# Made for this one phone (J072F, MT6260). Do not use it on another phone.

param(
    [switch]$Restore,
    [int]$WaitSeconds = 900,
    [string]$BackupDir = '',
    [string]$Port = '',
    [string]$TestWord = ''      # only for the simulator
)

$ErrorActionPreference = 'Stop'
$script:sp = $null
$UsbKey = 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB'
$LoadAddress = '70008000'
$FirmwareEnd = 0x367344         # the phone's software ends here
$PrivateStart = 0x3A0000        # the phone's own data starts here
$FirmwareSum = '015CF69FCE805D31B9AC19FA4E5561EE6BE082C39B5AC5B2FFF5188108667390'
$Sums = @{
    'write.bin' = '371FC74A0458FF7A2E2059F8C1FFD1931C2AB6BBC48E51A1C776D98927B78139'
    'block-5000.bin' = '83D2EAF96E24883155EE24926A7F461A7FE14892B42E1335B940E55C1F5567CE'
}

$ResultDir = Join-Path $PSScriptRoot 'results'
[void](New-Item -ItemType Directory -Force $ResultDir)
$LogFile = Join-Path $ResultDir ('change-{0}.txt' -f (Get-Date -Format 'yyyyMMdd-HHmmss'))

function Write-Log([string]$text) {
    Add-Content -Path $LogFile -Value ('{0} {1}' -f (Get-Date -Format 'HH:mm:ss.fff'), $text) -Encoding ASCII
}

function Say([string]$text, [string]$color = 'Gray') {
    Write-Host $text -ForegroundColor $color
    Write-Log $text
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

# ---- Writing -------------------------------------------------------------------

# Sends one block. The phone answers O when all of it arrived well, then K when it is
# written and read back. Without the O nothing was touched.
function Put-Block([int]$at, [byte[]]$data, [string]$what) {
    if ($data.Length -ne 4096 -or $at -ne 0x5000) { throw 'Wrong block.' }
    [uint64]$sum = $at
    foreach ($b in $data) { $sum = (((($sum -shl 5) -band 0xFFFFFFFFL) -bor ($sum -shr 27)) + $b) -band 0xFFFFFFFFL }
    $all = New-Object byte[] 4104
    $all[0] = 66
    $all[1] = [byte](($at -shr 16) -band 255); $all[2] = [byte](($at -shr 8) -band 255); $all[3] = [byte]($at -band 255)
    [Array]::Copy($data, 0, $all, 4, 4096)
    for ($i = 0; $i -lt 4; $i++) { $all[4100 + $i] = [byte](($sum -shr (8 * $i)) -band 255) }
    for ($i = 0; $i -lt $all.Length; $i += 64) { $script:sp.Write($all, $i, [Math]::Min(64, $all.Length - $i)) }
    $a = [char](Read-Bytes 1)[0]
    if ($a -ne 'O') { throw "$what did not arrive correctly. Nothing was touched." }
    $a = [char](Read-Bytes 1)[0]
    if ($a -ne 'K') { throw "$what was not written correctly (answer $a). Do not switch the phone on. Send me this window." }
    Say "  DONE  $what" 'Green'
}

function Get-Part([byte[]]$from, [int]$at) {
    $d = New-Object byte[] 4096
    [Array]::Copy($from, $at, $d, 0, 4096)
    return ,$d
}

function Test-Same([byte[]]$a, [byte[]]$b) { return (Get-Sum $a 0 $a.Length) -eq (Get-Sum $b 0 $b.Length) }

function Read-Part([int]$at) {
    $d = New-Object byte[] 4096
    for ($o = 0; $o -lt 4096; $o += 1024) { [Array]::Copy((Read-Block ($at + $o) 1024), 0, $d, $o, 1024) }
    return ,$d
}

# ---- Main ---------------------------------------------------------------------

Write-Host ''
Write-Host $(if ($Restore) { 'RESTORE THE ORIGINAL START' } else { 'MAKE OUR MENU PERMANENT' }) -ForegroundColor Cyan
foreach ($f in $Sums.Keys) {
    if ((Get-FileHash (Join-Path $PSScriptRoot $f)).Hash -ne $Sums[$f]) { Say "$f is damaged, so nothing was started." 'Red'; exit 1 }
}
$code = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'write.bin'))
$caller = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'block-5000.bin'))

# Any backup copy that holds exactly the original software will do.
$backup = $null
foreach ($f in @(Find-Backup)) {
    $b = [IO.File]::ReadAllBytes($f.FullName)
    if ((Get-Sum $b 0 $FirmwareEnd) -eq $FirmwareSum) { $backup = $b; break }
}
if (-not $backup) { Say 'No backup with the original software was found, so nothing was started.' 'Red'; exit 1 }
$oldCaller = Get-Part $backup 0x5000
Say 'The backup with the original is here.' 'Green'

Write-Host ''
Write-Host '1. Switch the phone off. If it does not react, take the battery out and put it back.'
Write-Host '2. Plug the cable in. My phone needs no key; if yours does, hold it.'
Write-Host '3. Leave the cable alone until this window says CONNECTED.'
if (-not (Open-Phone $WaitSeconds)) { Say 'RESULT: no connection. Nothing was changed.' 'Yellow'; exit 1 }

$result = 0
$touched = $false
try {
    $script:sp.ReadTimeout = 5000
    $hw = Read-Info '80000008'
    if ($hw -ne 0x6260) { throw ('This is chip {0:X4}, not the MT6260 this was made for.' -f $hw) }
    Disable-Watchdog
    Show-Storage
    Say 'CONNECTED. Leave the cable and the battery alone.' 'Green'
    $hereCaller = Read-Part 0x5000
    if (-not $Restore) {
        $now = New-Object byte[] $PrivateStart
        for ($o = 0; $o -lt $PrivateStart; $o += 1024) {
            [Array]::Copy((Read-Block $o 1024), 0, $now, $o, 1024)
            if (($o % 65536) -eq 0) { Write-Progress -Activity 'Comparing the phone with the backup' -PercentComplete (100 * $o / $PrivateStart) }
        }
        Write-Progress -Activity 'Comparing' -Completed
        if (Test-Same $hereCaller $caller) { Say 'RESULT: our menu is permanent already. Nothing was changed.' 'Green'; exit 0 }
        if ((Get-Sum $now 0 $PrivateStart) -ne (Get-Sum $backup 0 $PrivateStart)) { throw 'The phone''s software differs from the backup. Nothing was changed.' }
        Say 'The phone is as expected.' 'Green'
    }

    Send-Program $code
    Start-Sleep -Milliseconds 100
    Send-Bytes ([byte[]]@(72))
    if ([Text.Encoding]::ASCII.GetString((Read-Bytes 4)) -ne 'NKW1') { throw 'The program did not answer as expected. Nothing was changed.' }
    Send-Bytes ([byte[]]@(73))
    $id = Read-Bytes 6
    Say ('Storage chip: {0:X2} {1:X2} {2:X2}, status {3:X2} {4:X2} {5:X2}' -f $id[0], $id[1], $id[2], $id[3], $id[4], $id[5])
    if (($id[2] -ne 0x16 -and $id[2] -ne 0x36) -or ($id[3] -band 0xFC) -ne 0) { throw 'The storage chip is not as expected. Nothing was changed.' }

    Write-Host ''
    $word = if ($Restore) { 'RESTORE' } else { 'WRITE' }
    if ($Restore) { Write-Host 'This puts the original block back.' -ForegroundColor Cyan }
    else { Write-Host 'After this the phone starts with our menu by itself.' -ForegroundColor Cyan }
    Write-Host ''
    Write-Host 'THE PHONE''S SCREEN IS BLACK NOW. THAT IS NORMAL. Do not wait for the menu.' -ForegroundColor Yellow
    Write-Host 'Nothing is written yet. The writing starts only when you type the word.' -ForegroundColor Yellow
    $words = @(([string]$TestWord).Split(','))
    $answer = ''
    while ($true) {
        if ($TestWord) { $answer = $words[0]; $words = @($words | Select-Object -Skip 1) }
        else { $answer = Read-Host "Type the word $word here on the PC, then press ENTER (or type STOP to stop)" }
        Write-Log "ANSWER $answer"
        $answer = ([string]$answer).Trim().ToUpper()
        if ($answer -ceq $word) { break }
        if ($answer -ceq 'STOP') { throw 'Stopped by you. Nothing was changed.' }
        Write-Host "That was not the word $word. Nothing was written. Please try again." -ForegroundColor Yellow
    }

    $script:sp.ReadTimeout = 60000
    Write-Host 'DO NOT TOUCH THE CABLE OR THE BATTERY.' -ForegroundColor Yellow
    $touched = $true
    if ($Restore) {
        Put-Block 0x5000 $oldCaller 'The original block'
        Say 'RESULT: THE ORIGINAL IS BACK.' 'Green'
    } else {
        Put-Block 0x5000 $caller 'The block with our starter'
        Say 'RESULT: OUR MENU IS PERMANENT.' 'Green'
    }
    Write-Host 'The screen is still black. Unplug the cable, take the battery out, put it back,'
    Write-Host 'then switch the phone on with the red key.'
} catch {
    Say "Stopped: $($_.Exception.Message)" 'Red'
    if ($touched) { Say 'Something may be half written. Run RESTORE ORIGINAL.cmd, it repairs this.' 'Yellow' }
    $result = 4
} finally { Close-Phone }
Write-Host "The result is saved in $LogFile"
exit $result
