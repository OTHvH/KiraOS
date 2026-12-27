# phone-check.ps1 - asks a MediaTek keypad phone which chip it has.
#
# Read-only for the phone's storage: this script contains no erase, flash-write
# or upload command. On MT6260/MT6261 it changes two temporary chip registers
# (watchdog off, and flash visible for reading). Both reset when the battery is
# taken out.
#
#   Chip check only:  powershell -ExecutionPolicy Bypass -File phone-check.ps1
#   Check + backup:   powershell -ExecutionPolicy Bypass -File phone-check.ps1 -Backup
#
# Protocol reference: https://github.com/ilyakurdyukov/mediatek_flash

param(
    [switch]$Backup,
    [int]$WaitSeconds = 180,
    [string]$OutDir = (Join-Path $HOME 'phone-backup'),
    [string]$Port = ''
)

$ErrorActionPreference = 'Stop'
$script:sp = $null
$UsbKey = 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB'

function Get-BootPortNames {
    # COM names Windows has given to the MediaTek boot mode (USB ID 0E8D:0003).
    $names = @()
    foreach ($k in @(Get-ChildItem "$UsbKey\VID_0E8D&PID_0003*" -ErrorAction SilentlyContinue)) {
        foreach ($inst in @(Get-ChildItem $k.PSPath -ErrorAction SilentlyContinue)) {
            $p = Get-ItemProperty (Join-Path $inst.PSPath 'Device Parameters') -ErrorAction SilentlyContinue
            if ($p -and $p.PortName) { $names += $p.PortName }
        }
    }
    return $names
}

function Test-BootModeSeen {
    return [bool]@(Get-ChildItem "$UsbKey\VID_0E8D&PID_0003*" -ErrorAction SilentlyContinue).Count
}

function Send-Bytes([byte[]]$b) { $script:sp.Write($b, 0, $b.Length) }

function Read-Bytes([int]$n) {
    $buf = New-Object byte[] $n
    $got = 0
    while ($got -lt $n) { $got += $script:sp.Read($buf, $got, $n - $got) }
    return ,$buf
}

function Send-Echo([byte[]]$b) {
    Send-Bytes $b
    $r = Read-Bytes $b.Length
    for ($i = 0; $i -lt $b.Length; $i++) {
        if ($r[$i] -ne $b[$i]) { throw 'The phone gave an unexpected answer.' }
    }
}

function Get-BE32([uint32]$v) {
    $b = [BitConverter]::GetBytes($v)
    [Array]::Reverse($b)
    return ,$b
}

function Get-BE16([uint16]$v) {
    $b = [BitConverter]::GetBytes($v)
    [Array]::Reverse($b)
    return ,$b
}

function Read-U16 { $r = Read-Bytes 2; return [int]$r[0] * 256 + [int]$r[1] }

function Assert-Status {
    $s = Read-U16
    if ($s -ge 0xff) { throw ('The phone refused the command (status 0x{0:X4}).' -f $s) }
}

function Read-Info([uint32]$addr) {
    Send-Echo ([byte[]]@(0xA2)); Send-Echo (Get-BE32 $addr); Send-Echo (Get-BE32 1)
    return Read-U16
}

function Read-Block([uint32]$addr, [int]$size) {
    Send-Echo ([byte[]]@(0xD1)); Send-Echo (Get-BE32 $addr); Send-Echo (Get-BE32 ([uint32]($size / 4)))
    Assert-Status
    $d = Read-Bytes $size
    Assert-Status
    for ($i = 0; $i -lt $size; $i += 4) { [Array]::Reverse($d, $i, 4) }
    return ,$d
}

# The only two register writes in this script. Neither address is storage.
function Disable-Watchdog {
    Send-Echo ([byte[]]@(0xD2)); Send-Echo (Get-BE32 ([Convert]::ToUInt32('A0030000', 16))); Send-Echo (Get-BE32 1)
    Assert-Status; Send-Echo (Get-BE16 0x2200); Assert-Status
}

function Show-FlashForReading {
    $reg = [Convert]::ToUInt32('A0510000', 16)
    $v = [BitConverter]::ToUInt32((Read-Block $reg 4), 0)
    if (($v -band 2) -eq 0) {
        Send-Echo ([byte[]]@(0xD4)); Send-Echo (Get-BE32 $reg); Send-Echo (Get-BE32 1)
        Assert-Status; Send-Echo (Get-BE32 ([uint32]($v -bor 2))); Assert-Status
    }
}

function Connect-Phone {
    $hs = [byte[]]@(0xA0, 0x0A, 0x50, 0x05)
    for ($i = 0; $i -lt 4; $i++) {
        Send-Bytes ([byte[]]@($hs[$i]))
        $r = (Read-Bytes 1)[0]
        if ($i -eq 0 -and $r -eq $hs[0]) { return }   # already connected
        if (($r -bxor $hs[$i]) -ne 0xFF) { throw 'The phone gave an unexpected answer.' }
    }
}

function Test-Same([byte[]]$a, [byte[]]$b) {
    return [Convert]::ToBase64String($a) -eq [Convert]::ToBase64String($b)
}

function Get-FlashSize {
    # Past its real end, this kind of flash usually repeats from the start.
    $probes = @(0x0, 0x10000, 0x40000)
    foreach ($mb in 4, 8) {
        $same = $true
        foreach ($o in $probes) {
            if (-not (Test-Same (Read-Block ([uint32]$o) 256) (Read-Block ([uint32]($o + $mb * 1MB)) 256))) { $same = $false; break }
        }
        if ($same) { return $mb * 1MB }
    }
    return 16MB
}

function Save-Flash([string]$file, [int]$size, [string]$label) {
    $fs = [IO.File]::Open($file, [IO.FileMode]::CreateNew)
    try {
        for ($off = 0; $off -lt $size; $off += 1024) {
            $d = Read-Block ([uint32]$off) 1024
            $fs.Write($d, 0, $d.Length)
            if (($off % 65536) -eq 0) {
                Write-Progress -Activity $label -Status ('{0:N1} of {1} MB' -f ($off / 1MB), ($size / 1MB)) -PercentComplete (100 * $off / $size)
            }
        }
    } finally { $fs.Close(); Write-Progress -Activity $label -Completed }
}

Write-Host ''
Write-Host 'PHONE CHECK (does not write to the phone''s storage)' -ForegroundColor Cyan
Write-Host '1. Unplug the USB cable. Switch the phone off.'
Write-Host '2. Plug the cable in. My phone needs no key; if nothing happens, hold one (start with the green call key).'
Write-Host '3. Wait 5 seconds. The screen should stay dark.'
Write-Host '4. Nothing here? Unplug, take the battery out for 10 seconds, try the next key:'
Write-Host '   centre key, 0, #, 9, 3, *, down, left soft key, right soft key.'
Write-Host ''
Write-Host "Waiting up to $WaitSeconds seconds for the phone. Press Ctrl+C to stop."

$end = (Get-Date).AddSeconds($WaitSeconds)
$lastError = ''
$connected = $false
while (-not $connected -and (Get-Date) -lt $end) {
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
            Connect-Phone
            $connected = $true
            break
        } catch {
            $lastError = $_.Exception.Message
            if ($script:sp) { try { $script:sp.Dispose() } catch { } }
        }
    }
    if (-not $connected) { Start-Sleep -Milliseconds 50 }
}

if (-not $connected) {
    Write-Host ''
    Write-Host 'RESULT: no connection.' -ForegroundColor Yellow
    if ($lastError) { Write-Host "The boot port appeared, but talking to it failed: $lastError" }
    elseif (Test-BootModeSeen) { Write-Host 'Windows has seen the MediaTek boot mode (0E8D:0003), but there was no usable COM port.' }
    else { Write-Host 'Windows never saw the MediaTek boot mode. Either this phone needs a held key, or it uses another way in.' }
    exit 1
}

$result = 0
try {
    $sw = Read-Info ([Convert]::ToUInt32('80000000', 16))
    $sw2 = Read-Info ([Convert]::ToUInt32('80000004', 16))
    $hw = Read-Info ([Convert]::ToUInt32('80000008', 16))
    $hw2 = Read-Info ([Convert]::ToUInt32('8000000C', 16))
    Write-Host ''
    Write-Host ('RESULT: chip code {0:X4}:{1:X4}, version {2:X4}:{3:X4}' -f $hw, $hw2, $sw, $sw2) -ForegroundColor Green
    $known = ($hw -eq 0x6261 -or $hw -eq 0x6260)
    if ($known) { Write-Host ('This is a MediaTek MT{0:X4}.' -f $hw) -ForegroundColor Green }
    else { Write-Host 'This is not an MT6260 or MT6261. Send this line back before doing anything else.' -ForegroundColor Yellow }

    if ($Backup -and -not $known) { Write-Host 'Backup skipped: this script only knows how to read MT6260 and MT6261.'; $result = 2 }
    elseif ($Backup) {
        Disable-Watchdog
        Show-FlashForReading
        $size = Get-FlashSize
        [void](New-Item -ItemType Directory -Force $OutDir)
        $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
        $a = Join-Path $OutDir "phone-$stamp-copy1.bin"
        $b = Join-Path $OutDir "phone-$stamp-copy2.bin"
        Write-Host ('Reading {0} MB twice. Leave the cable alone.' -f ($size / 1MB))
        Save-Flash $a $size 'Backup, copy 1 of 2'
        Save-Flash $b $size 'Backup, copy 2 of 2'
        $ha = (Get-FileHash $a -Algorithm SHA256).Hash
        if ($ha -eq (Get-FileHash $b -Algorithm SHA256).Hash) {
            Write-Host 'BACKUP OK: both copies are identical.' -ForegroundColor Green
            Write-Host "Saved in $OutDir"
            Write-Host 'Keep these files private. They can contain your IMEI, contacts and messages.' -ForegroundColor Yellow
        } else { Write-Host 'BACKUP NOT RELIABLE: the two copies differ. Run it again.' -ForegroundColor Red; $result = 3 }
    }
} catch {
    Write-Host "Stopped: $($_.Exception.Message)" -ForegroundColor Red
    $result = 4
} finally { try { $script:sp.Dispose() } catch { } }
Write-Host 'Finished. Unplug the cable, take the battery out for 10 seconds, then start the phone normally.'
exit $result
