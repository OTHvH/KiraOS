# screen-test.ps1 - lights both screens of the phone, learns its keys, plays Snake.
#
# Nothing here writes to the phone's storage. The small program (payload.bin)
# goes into the chip's temporary memory, has no flash code, and refuses writes
# to anything except clock, watchdog, pin, screen, keypad and light registers.
# Taking the battery out for 10 seconds undoes everything.
#
# The values below were taken from this phone's own firmware
# (J072F, MT6260, JD9853 screen). Do not use them on another phone.

param(
    [int]$WaitSeconds = 180,
    [string]$Port = '',
    [string]$TestKeys = ''      # only for the simulator: a file that stands in for the PC keyboard
)

$ErrorActionPreference = 'Stop'
$script:sp = $null
$script:running = $false
$script:outerOk = $false
$script:draw = $false        # becomes true once the screen block has its clock
$script:lastMinute = ''
$UsbKey = 'HKLM:\SYSTEM\CurrentControlSet\Enum\USB'
$LoadAddress = '70008000'
$PayloadId = 'NK03'

$ResultDir = Join-Path $PSScriptRoot 'results'
[void](New-Item -ItemType Directory -Force $ResultDir)
$LogFile = Join-Path $ResultDir ('test-{0}.txt' -f (Get-Date -Format 'yyyyMMdd-HHmmss'))
$TriedFile = Join-Path $ResultDir 'tried-v3.txt'
$KeyFile = Join-Path $PSScriptRoot 'keymap.txt'
$BestFile = Join-Path $PSScriptRoot 'best-score.txt'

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

# Waits for one of the given PC keys, and keeps the outer clock right.
function Wait-PcKey([string]$text, [string[]]$allowed) {
    Write-Host $text -ForegroundColor Cyan
    Write-Log "ASK $text"
    if (-not $TestKeys) { while ([Console]::KeyAvailable) { [void][Console]::ReadKey($true) } }
    while ($true) {
        $k = Get-PcKey
        if ($k -and $allowed -contains $k) { return $k }
        if ($script:outerOk) { Show-Clock }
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

# ---- Talking to the test program --------------------------------------------

function Send-Packet([int]$cmd, [byte[]]$data) {
    $n = $data.Length
    $b = New-Object byte[] ($n + 3)
    $b[0] = $cmd; $b[1] = $n
    $sum = $cmd -bxor $n
    for ($i = 0; $i -lt $n; $i++) { $b[$i + 2] = $data[$i]; $sum = $sum -bxor $data[$i] }
    $b[$n + 2] = $sum
    Send-Bytes $b
}

function Invoke-Phone([int]$cmd, [byte[]]$data, [int]$replyLength = 0) {
    Send-Packet $cmd $data
    $r = Read-Bytes 2
    if ($r[0] -ne $cmd) { throw 'The program on the phone gave an unexpected answer.' }
    if ($r[1] -ne 0) { throw ('The program on the phone refused command {0} (code {1}).' -f $cmd, $r[1]) }
    if ($replyLength) { return ,(Read-Bytes $replyLength) }
}

$Empty = New-Object byte[] 0

function Close-Phone {
    $script:running = $false
    $script:draw = $false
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

# From boot mode to a running test program.
function Start-Program {
    $script:sp.ReadTimeout = 5000
    $hw = Read-Info '80000008'
    if ($hw -ne 0x6260) { throw ('This is chip {0:X4}, not the MT6260 this test was made for.' -f $hw) }
    Disable-Watchdog
    Send-Program $code
    Start-Sleep -Milliseconds 100
    Test-Hello
    $script:running = $true
}

function Test-Hello {
    $r = Invoke-Phone 1 $Empty 4
    if ([Text.Encoding]::ASCII.GetString($r) -ne $PayloadId) { throw 'The test program did not answer as expected.' }
}

function Read-Reg([string]$addr, [int]$bits = 32) {
    $cmd = 2
    if ($bits -eq 16) { $cmd = 3 }
    $r = Invoke-Phone $cmd (Get-BE $addr) 4
    return [long]$r[0] * 16777216 + [long]$r[1] * 65536 + [long]$r[2] * 256 + [long]$r[3]
}

function Write-Reg([string]$addr, [long]$value, [int]$bits = 32) {
    Write-Log ('write{0} {1} = {2:X8}' -f $bits, $addr, $value)
    [void](Invoke-Phone 4 (Get-BE ('{0:X2}{1}{2:X8}' -f ($bits / 8), $addr, $value)))
}

# Clears the bits in $clear, then sets the bits in $set.
function Edit-Reg([string]$addr, [string]$clear, [string]$set, [int]$bits = 32) {
    $keep = [long]4294967295 -bxor [Convert]::ToInt64($clear, 16)
    $v = ((Read-Reg $addr $bits) -band $keep) -bor [Convert]::ToInt64($set, 16)
    Write-Reg $addr $v $bits
}

function Send-Lcd([string]$hex, [int]$screen = 0) { [void](Invoke-Phone 6 (Get-BE ('{0:X2}{1}' -f $screen, $hex))) }

function Set-Pace([int]$loops) { [void](Invoke-Phone 10 (Get-BE ('{0:X4}' -f $loops))) }

function Show-Box([int]$x, [int]$y, [int]$w, [int]$h, [string]$color, [int]$screen = 0) {
    if (-not $script:draw) { return }
    [void](Invoke-Phone 7 (Get-BE ('{0:X2}{1:X4}{2:X4}{3:X4}{4:X4}{5}00000000' -f $screen, $x, $y, $w, $h, $color)))
}

function Show-RoundBox([int]$x, [int]$y, [int]$w, [int]$h, [int]$radius, [string]$color, [string]$back) {
    if (-not $script:draw) { return }
    [void](Invoke-Phone 16 (Get-BE ('00{0:X4}{1:X4}{2:X4}{3:X4}{4}{5}{6:X2}' -f $x, $y, $w, $h, $color, $back, $radius)))
}

function Show-Text([int]$x, [int]$y, [string]$text, [int]$scale, [string]$color = 'FFFF', [string]$back = '0000', [int]$screen = 0) {
    if (-not $script:draw) { return }
    $hex = '{0:X2}{1:X4}{2:X4}{3:X2}{4}{5}' -f $screen, $x, $y, $scale, $color, $back
    foreach ($c in $text.ToUpper().ToCharArray()) { $hex += '{0:X2}' -f [int]$c }
    [void](Invoke-Phone 8 (Get-BE $hex))
}

# Text in the middle of a stretch of $width pixels that starts at $x.
function Show-Centred([int]$x, [int]$width, [int]$y, [string]$text, [int]$scale, [string]$color = 'FFFF', [string]$back = '0000', [int]$screen = 0) {
    Show-Text ($x + [int][Math]::Floor(($width - $scale * (6 * $text.Length - 1)) / 2)) $y $text $scale $color $back $screen
}

function Write-Registers([string]$title) {
    Write-Log "REGISTERS $title"
    foreach ($group in $Registers) {
        $line = ''
        foreach ($a in $group.Address) { $line += (' {0}={1:X}' -f $a, (Read-Reg $a $group.Bits)) }
        Write-Log ('{0}:{1}' -f $group.Name, $line)
    }
}

# ---- Values from this phone's firmware --------------------------------------

$Registers = @(
    @{ Name = 'clock'; Bits = 32; Address = 'A0010100','A0010104','A0010108','A0010110','A001011C' }
    @{ Name = 'pll'; Bits = 16; Address = 'A0170048','A017004C','A0170100','A0170104','A0170140','A0170180','A0170184','A0170700' }
    @{ Name = 'pin mode'; Bits = 32; Address = 'A0020C00','A0020C10','A0020C20','A0020C30','A0020C40','A0020C50','A0020C60','A0020C70','A0020C80','A0020C90' }
    @{ Name = 'pin input'; Bits = 16; Address = 'A0020400','A0020410','A0020420','A0020430','A0020440' }
    @{ Name = 'lights'; Bits = 16; Address = 'A0700C00','A0700C08','A0700C10','A0700C14','A0700C20','A0700C24','A0700C30','A0700C34','A0700C40','A0700C44','A0700C80' }
    @{ Name = 'power (only read)'; Bits = 16; Address = 'A0700A00','A0700A08','A0700A10','A0700A14','A0700A24','A0700A28','A0700A30','A0730048' }
    @{ Name = 'keypad'; Bits = 16; Address = 'A00D0000','A00D0004','A00D0008','A00D000C','A00D0010','A00D0014','A00D0018','A00D001C','A00D0020','A00D0024' }
)
$ScreenRegisters = 'A0450000','A045000C','A0450010','A0450018','A045001C','A0450028','A0450050','A0450054','A0450080','A0450088','A045008C'

# Pin table, in the phone's own order.
$PinTable = @(
    @{ Base = 'A0020C'; Bits = 32; Value = '11111111','11111111','13110100','11101111','22221111','11131102','11111111','11111111','11111111','11111111' }
    @{ Base = 'A00200'; Bits = 16; Value = 'F806','F0BF','6DFF','F600','01FF' }
    @{ Base = 'A00205'; Bits = 16; Value = '07F8','0F00','1000','0000','0000' }
    @{ Base = 'A00201'; Bits = 16; Value = '07F8','1F00','9200','09FF','0000' }
    @{ Base = 'A00202'; Bits = 16; Value = '0000','0000','0000','0000','0000' }
    @{ Base = 'A00203'; Bits = 16; Value = '0006','0080','4560','0000','0010' }
    @{ Base = 'A0020A'; Bits = 16; Value = '2C00','FFD4','03FF' }
    @{ Base = 'A0020B'; Bits = 16; Value = 'D3C0','002B','03F0','0000','0000','0000' }
)

# First byte is the command, the rest is its data.
$PanelSetup = @(
    'DF9853','DE00','B240','B7003D0065','BB3C2F55736FF0','C044A4','C112','C37D081406C9726C77','C40005A0790A0B16790A0B1682',
    'C83F191D171F2A272A2D2F332F2F2F22023F361D171F25252A2D2F332F2F2D2502','D004066B0F00','D70030','E614','DE01','BB04','D712',
    'B70313EF3838','C11415C0','C2063A','C47212','BE00','DE00','3500','3A05','2A000000EF','2B0000013F'
)

# The outer screen is one of these three. Its number tells which one, and the
# last one is what the firmware uses when the number is not known.
# A text such as [120] is a pause in milliseconds.
$OuterScreens = @(
    @{ Name = 'NV3023'; Id = '9812'; X = 0; Y = 0; Setup = @(
        'FFA5','3E09','3A65','8200','630F','640F','B434','B530','8303','8604','8716','8816','892A','9363','9681','C310','E600','9901',
        '700A','7110','7215','730E','7416','751B','763C','770A','7804','793F','7A03','7B08','7C10','7D0A','7E09','7F1E',
        'A00D','A13E','A20C','A30F','A40B','A523','A646','A704','A805','A940','AA0A','AB12','AC0D','AD06','AE36','AF1E',
        'FF00','11','[120]','3688','21','29','[10]') }
    @{ Name = 'GC9107'; Id = '4883'; X = 0; Y = 0; Setup = @(
        'FE','EF','B0C0','B22F','B313','B619','B701','ACC8','AB0F','B400','A822','3A05','B808','E827','E947','EA44','EBE0','C63F','C71D',
        'F00F202535263F306026030009131A','F100287F39A50F30600005010F0F1F','F40000FF','[120]','11','[120]','29','[120]') }
    @{ Name = 'ST7735S'; Id = ''; X = 2; Y = 3; Setup = @(
        '11','[120]','B1023536','B2023536','B3023536023536','B403','C0A20284','C1C5','C20D00','C38D2A','C48DEE','C503','36C8',
        'E0121C1018332C252828272F3C00030310','E1121C10182D28232828262F3B00030310','3A05','29','[10]') }
)

# The phone's own key table, read from its firmware: key = keypad bits.
# The first run on the real phone agrees with it (up is bit 8).
$PhoneKeys = @{
    'UP' = 8; 'DOWN' = 4; 'LEFT' = 2; 'RIGHT' = 6; 'LEFT SOFT' = 44; 'RIGHT SOFT' = 33; 'GREEN CALL' = 11; 'RED END' = 10
    '1' = 13; '2' = 24; '3' = 35; '4' = 15; '5' = 26; '6' = 37; '7' = 17; '8' = 28; '9' = 39; '*' = 19; '0' = 30; '#' = 41
    'VOLUME UP' = 48; 'VOLUME DOWN' = 50
}
$PowerKey = 80      # the power key has its own input: number 5, bit 0

# Order of the questions, and the place of each key in the drawing on the phone.
$Keys = @(
    @{ Name = 'LEFT SOFT';   Label = '-';    Box = 24,62,46,24;   Where = 'the small dash at the top left' }
    @{ Name = 'RIGHT SOFT';  Label = '-';    Box = 170,62,46,24;  Where = 'the small dash at the top right' }
    @{ Name = 'UP';          Label = '$';    Box = 104,62,32,28;  Where = 'arrow up' }
    @{ Name = 'DOWN';        Label = '%';    Box = 104,130,32,28; Where = 'arrow down' }
    @{ Name = 'LEFT';        Label = '<';    Box = 74,94,28,32;   Where = 'arrow left' }
    @{ Name = 'RIGHT';       Label = '>';    Box = 138,94,28,32;  Where = 'arrow right' }
    @{ Name = 'OK';          Label = 'OK';   Box = 104,94,32,32;  Where = 'the middle key between the arrows' }
    @{ Name = 'MENU';        Label = 'MENU'; Box = 24,92,46,30;   Where = 'the key with three lines, on the left' }
    @{ Name = 'BACK';        Label = 'BACK'; Box = 170,92,46,30;  Where = 'the back or delete key, on the right' }
    @{ Name = 'GREEN CALL';  Label = 'CALL'; Box = 24,128,46,30;  Where = 'the green phone key' }
    @{ Name = 'RED END';     Label = 'END';  Box = 170,128,46,30; Where = 'the red key. One SHORT press, do not hold it' }
    @{ Name = '1'; Label = '1'; Box = 24,166,60,26 }, @{ Name = '2'; Label = '2'; Box = 90,166,60,26 }, @{ Name = '3'; Label = '3'; Box = 156,166,60,26 }
    @{ Name = '4'; Label = '4'; Box = 24,196,60,26 }, @{ Name = '5'; Label = '5'; Box = 90,196,60,26 }, @{ Name = '6'; Label = '6'; Box = 156,196,60,26 }
    @{ Name = '7'; Label = '7'; Box = 24,226,60,26 }, @{ Name = '8'; Label = '8'; Box = 90,226,60,26 }, @{ Name = '9'; Label = '9'; Box = 156,226,60,26 }
    @{ Name = '*'; Label = '*'; Box = 24,256,60,26 }, @{ Name = '0'; Label = '0'; Box = 90,256,60,26 }, @{ Name = '#'; Label = '#'; Box = 156,256,60,26 }
    @{ Name = 'VOLUME UP';   Label = '+';    Box = 222,92,16,34;  Where = 'the long bar on the right side, upper end' }
    @{ Name = 'VOLUME DOWN'; Label = '-';    Box = 222,130,16,34; Where = 'the long bar on the right side, lower end' }
    @{ Name = 'SIDE BUTTON'; Label = '';     Box = 2,92,14,34;    Where = 'the short button on the left side' }
)

# ---- Steps ------------------------------------------------------------------

function Set-Pins {
    foreach ($t in $PinTable) {
        for ($i = 0; $i -lt $t.Value.Length; $i++) {
            Write-Reg ('{0}{1:X}0' -f $t.Base, $i) ([Convert]::ToInt64($t.Value[$i], 16)) $t.Bits
        }
    }
}

function Set-Light([int]$step) {
    # Current sources 1 to 3 feed the screens. Source 0 (A0700C10) is the white
    # camera light: it is not in this list, and the program on the phone switches
    # it off at the start and refuses to switch it on.
    foreach ($n in 2..4) {
        if ($step -gt 0) { Edit-Reg "A0700C${n}4" '0' '1' 16; Write-Reg "A0700C${n}0" (16 * $step + 3) 16 }
        else { Write-Reg "A0700C${n}0" 0 16 }
    }
}

# Ways to give the screen block its clock, most likely first. A wrong one only
# freezes the chip until it restarts.
$ClockWays = @(
    @{ Name = 'phone'; Source = '0' }                # as in the phone's own start-up code
    @{ Name = 'generator'; Source = '0'; Edit = @('A0170640','1'), @('A0170100','1') }
    @{ Name = 'generator2'; Source = '0'; Edit = @('A0170640','1'), @('A0170100','1'); Zero = 'A0170700','A017004C','A0170048' }
    @{ Name = 'source1'; Source = '80' }
    @{ Name = 'source2'; Source = '100' }
    @{ Name = 'source3'; Source = '180' }
)

function Start-Clock([hashtable]$way) {
    if ($way.Name -eq 'phone') { [void](Invoke-Phone 5 $Empty); Start-Sleep -Milliseconds 50; Test-Hello }
    foreach ($e in $way.Edit) { if ($e) { Edit-Reg $e[0] '0' $e[1] 16; Start-Sleep -Milliseconds 5; Test-Hello } }
    foreach ($a in $way.Zero) { if ($a) { Write-Reg $a 0 16; Start-Sleep -Milliseconds 5; Test-Hello } }
}

# While this is on, the chip restarts by itself about 3 seconds after a freeze.
# The values follow the phone's own start-up code.
function Set-SelfRestart([bool]$on) {
    if ($on) { Write-Reg 'A0030004' 0x1808; Write-Reg 'A0030000' 0x2205 }
    else { Write-Reg 'A0030000' 0x2200 }
}

# False if the screen block takes a command but then stays busy: it has no clock.
function Test-ScreenClock {
    $before = -1
    foreach ($i in 1, 2, 3) {
        $r = Invoke-Phone 11 $Empty 6
        Write-Log ('screen state ' + [BitConverter]::ToString($r))
        if ($before -lt 0) { $before = $r[1] }
        if (($r[5] -band 0x21) -band (-bnot $before)) { return $false }
    }
    return $true
}

function Start-Screen([string]$source = '0') {
    Write-Reg 'A0010320' 0x81                      # screen clocks on
    Write-Reg 'A045000C' 1 16; Write-Reg 'A045000C' 0 16
    Write-Reg 'A0450004' 0 16
    foreach ($a in 'A0450050','A0450054','A0450240','A0450080') { Write-Reg $a 0 }
    Edit-Reg 'A001011C' '180' $source
    Edit-Reg 'A0450018' 'C0' '0' 16
    Edit-Reg 'A0450028' '1F' '01000008'
    Edit-Reg 'A045001C' 'FFFFFF' '7700'
    # The same block drives the outer screen, on its second port.
    Edit-Reg 'A0450018' 'C000' '0' 16
    Edit-Reg 'A0450028' 'F00' '01000000'
    Edit-Reg 'A0450020' 'FFFFFF' '11EE11'
    Edit-Reg 'A0020800' '700' '700'
    Start-Sleep -Milliseconds 10
    Edit-Reg 'A0020C50' 'F000' '1000'
    Write-Reg 'A0450010' 1 16; Start-Sleep -Milliseconds 20
    Write-Reg 'A0450010' 0 16; Start-Sleep -Milliseconds 20
    Write-Reg 'A0450010' 1 16; Start-Sleep -Milliseconds 130
    Write-Reg 'A045000C' 1 16; Write-Reg 'A045000C' 0 16
    Write-Reg 'A0450080' 0x10
    Write-Reg 'A0450088' ([Convert]::ToInt64('A0450F80', 16))
    Write-Reg 'A045008C' ([Convert]::ToInt64('A0450F90', 16))
    if (-not (Test-ScreenClock)) { return $false }
    $script:draw = $true
    foreach ($c in $PanelSetup) { Send-Lcd $c }
    Send-Lcd '11'; Start-Sleep -Milliseconds 130
    Show-Box 0 0 240 320 '0000'
    Send-Lcd '29'; Start-Sleep -Milliseconds 20
    return $true
}

# ---- Outer screen ------------------------------------------------------------

function Show-Clock {
    $now = Get-Date
    $minute = '{0:D2}{1:D2}' -f $now.Hour, $now.Minute
    if ($minute -eq $script:lastMinute) { return }
    $script:lastMinute = $minute
    $months = 'JAN','FEB','MAR','APR','MAY','JUN','JUL','AUG','SEP','OCT','NOV','DEC'
    Show-Centred 0 128 14 ([string]$now.DayOfWeek) 2 '751F' '0000' 1
    Show-Text 6 40 $minute.Substring(0, 2) 4 'FFFF' '0000' 1
    Show-Text 54 40 ':' 4 'FFFF' '0000' 1
    Show-Text 78 40 $minute.Substring(2, 2) 4 'FFFF' '0000' 1
    Show-Centred 0 128 86 ('{0:D2} {1}' -f $now.Day, $months[$now.Month - 1]) 2 'FE60' '0000' 1
}

function Start-Outer([hashtable]$s) {
    Say "Starting the outer screen as $($s.Name)..."
    [void](Invoke-Phone 15 ([byte[]]@($s.X, $s.Y)))
    foreach ($c in $s.Setup) {
        if ($c[0] -eq '[') { Start-Sleep -Milliseconds ([int]$c.Trim('[', ']') + 10) }
        else { Send-Lcd $c 1 }
    }
    Show-Box 0 0 128 128 '0000' 1
    $script:lastMinute = ''
    Show-Clock
}

function Test-Outer([string]$source) {
    $r = Invoke-Phone 12 $Empty 4
    $id = '{0:X2}{1:X2}' -f $r[1], $r[2]
    Write-Log ('outer screen number ' + [BitConverter]::ToString($r))
    # The one that fits the number first, then the others.
    $order = @($OuterScreens | Where-Object { $_.Id -eq $id }) + @($OuterScreens | Where-Object { -not $_.Id })
    $order += @($OuterScreens | Where-Object { $_.Id -and $_.Id -ne $id })
    $first = $true
    foreach ($s in $order) {
        if (-not $first) {
            # Both screens share one reset line, so the main one starts again too.
            [void](Start-Screen $source)
            Show-Welcome
        }
        $first = $false
        Start-Outer $s
        $a = Wait-PcKey "Look at the small OUTER screen. Press a number on the PC:`n  1 = I see the time`n  2 = I see the time, but mirrored, upside down or in odd colours`n  3 = only lines or noise`n  4 = it is dark" @('1','2','3','4')
        if ($a -eq '1' -or $a -eq '2') {
            Say "The outer screen works as $($s.Name) (answer $a)." 'Green'
            $script:outerOk = $true
            return
        }
    }
    Say 'The outer screen does not work yet. Going on without it.' 'Yellow'
}

# The phone's own clock chip, only read. Returns the minutes to add to it to get
# the PC's time, or -1 when it does not run.
function Get-ClockOffset {
    $s1 = (Read-Reg 'A0710030' 16) -band 63
    Start-Sleep -Milliseconds 1300
    $s2 = (Read-Reg 'A0710030' 16) -band 63
    $m = Read-Reg 'A0710034' 16; $h = Read-Reg 'A0710038' 16
    Write-Log "clock chip: $h h $m min, $s1 s then $s2 s"
    $gone = ($s2 - $s1 + 60) % 60
    if ($gone -lt 1 -or $gone -gt 3 -or $m -gt 59 -or $h -gt 23) { return -1 }
    $now = Get-Date
    $seconds = ($now.Hour * 3600 + $now.Minute * 60 + $now.Second) - ($h * 3600 + $m * 60 + $s2)
    return [int](([Math]::Floor($seconds / 60 + 0.5) + 1440) % 1440)
}

# ---- Keys --------------------------------------------------------------------

function Read-Inputs {
    $r = Invoke-Phone 9 $Empty 36
    $v = New-Object int[] 18
    for ($i = 0; $i -lt 18; $i++) { $v[$i] = 256 * $r[2 * $i] + $r[2 * $i + 1] }
    return ,$v
}

# Learns what the inputs look like at rest. Bits that move by themselves, and
# keypad lines that always read as pressed (this phone has five unused ones),
# are left out from then on.
function Set-Rest {
    $told = $false
    $end = (Get-Date).AddSeconds(12)
    while ($true) {
        $v = Read-Inputs
        $down = @($PhoneKeys.Values | Where-Object { -not ($v[$_ -shr 4] -band (1 -shl ($_ -band 15))) })
        if (-not ($v[5] -band 1)) { $down += $PowerKey }
        if (-not $down.Count -or (Get-Date) -gt $end) { break }
        if (-not $told) { Write-Host 'Please let go of all keys on the phone...' -ForegroundColor Yellow; $told = $true }
        Start-Sleep -Milliseconds 50
    }
    $script:noise = New-Object int[] 18
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.ElapsedMilliseconds -lt 1000) {
        $n = Read-Inputs
        for ($i = 0; $i -lt 18; $i++) { $script:noise[$i] = $script:noise[$i] -bor ($n[$i] -bxor $v[$i]) }
        Start-Sleep -Milliseconds 5
    }
    $script:rest = Read-Inputs
    Write-Log ('at rest ' + (($script:rest | ForEach-Object { '{0:X4}' -f $_ }) -join ' '))
    Write-Log ('moving  ' + (($script:noise | ForEach-Object { '{0:X4}' -f $_ }) -join ' '))
}

# Numbers of all inputs that differ from their rest state: input * 16 + bit.
# When a real key is down, the slower and less certain inputs are left out.
function Get-Pressed {
    $v = Read-Inputs
    $ids = @()
    for ($i = 0; $i -lt 18; $i++) {
        $d = ($v[$i] -bxor $script:rest[$i]) -band (-bnot $script:noise[$i])
        if ($i -le 4) { $d = $d -band $script:rest[$i] }
        if ($i -eq 5) { $d = $d -band 1 }
        if ($i -eq 6 -and $ids.Count) { break }
        for ($b = 0; $d -and $b -lt 16; $b++) { if ($d -band (1 -shl $b)) { $ids += 16 * $i + $b } }
    }
    return ,$ids
}

# Waits, without a time limit, for a key on the phone (returns its numbers) or
# for S, B or F on the PC (returns the letter).
function Wait-Press {
    $last = ''
    $seen = @()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        $k = Get-PcKey
        if ('S','B','F' -contains $k) { return $k }
        $ids = Get-Pressed
        $t = $ids -join ','
        if ($t -ne $last) {
            # A quick tap that is over already. The keypad filters out flicker itself.
            if (-not $t -and $seen[0] -le $PowerKey) { return ,$seen }
            $last = $t; $seen = $ids; $sw.Restart()
            if ($t) { Write-Log "inputs changed: $t" }
        } elseif ($t) {
            $need = 25
            if ($ids[0] -gt $PowerKey) { $need = 60 }
            if ($sw.ElapsedMilliseconds -ge $need) { return ,$ids }
        } elseif ($script:outerOk) { Show-Clock }
        Start-Sleep -Milliseconds 5
    }
}

function Wait-Release {
    $sw = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        $ids = Get-Pressed
        if (-not $ids.Count) { return }
        if ($sw.ElapsedMilliseconds -gt 6000) {
            Write-Log ('still down after 6 seconds, ignored from now on: ' + ($ids -join ','))
            foreach ($id in $ids) { $script:noise[$id -shr 4] = $script:noise[$id -shr 4] -bor (1 -shl ($id -band 15)) }
            return
        }
        Start-Sleep -Milliseconds 10
    }
}

function Show-Key([hashtable]$k, [string]$color, [string]$ink) {
    $x, $y, $w, $h = $k.Box
    $scale = 2
    if ($k.Label.Length -gt 2) { $scale = 1 }
    Show-RoundBox $x $y $w $h ([Math]::Min(8, [int][Math]::Floor($w / 2))) $color '0000'
    if ($k.Label) { Show-Centred $x $w ($y + [int][Math]::Floor(($h - 7 * $scale) / 2)) $k.Label $scale $ink $color }
}

function Show-Line([int]$y, [string]$text, [int]$scale, [string]$color) {
    Show-Box 0 $y 240 (7 * $scale) '0000'
    if ($text) { Show-Centred 0 240 $y $text $scale $color }
}

function Save-KeyMap([hashtable]$map, [bool]$done) {
    $lines = @('; Keys of this phone: name = input numbers. Delete this file to set the keys again.')
    foreach ($k in $Keys) { if ($map.ContainsKey($k.Name)) { $lines += '{0}={1}' -f $k.Name, ($map[$k.Name] -join ',') } }
    if ($done) { $lines += '; complete' }
    Set-Content -Path $KeyFile -Value $lines -Encoding ASCII
}

function Read-KeyMap {
    if (-not (Test-Path $KeyFile)) { return $null }
    $lines = @(Get-Content $KeyFile)
    if ($lines -notcontains '; complete') { return $null }
    $map = @{}
    foreach ($l in $lines) {
        if ($l -match '^([^;].*)=([0-9,]+)$') { $map[$Matches[1]] = @($Matches[2].Split(',') | ForEach-Object { [int]$_ }) }
    }
    return $map
}

function Set-KeyMap {
    $map = @{}
    Write-Host ''
    Write-Host 'KEY SETUP. There is no time limit.' -ForegroundColor Cyan
    Write-Host 'Press the key that is asked for ON THE PHONE. It goes on to the next one by itself.'
    Write-Host 'On the PC keyboard:  B = go back one key    S = skip this key    F = finish now'
    Write-Host ''
    Show-Box 0 0 240 320 '0000'
    foreach ($k in $Keys) { Show-Key $k '39E7' 'FFFF' }
    $i = 0
    $repeat = ''
    while ($i -lt $Keys.Count) {
        $k = $Keys[$i]
        Show-Line 8 'PRESS' 2 'AD55'
        Show-Line 32 $k.Name 3 'FE60'
        Show-Key $k 'FE60' '0000'
        Write-Host ('{0,2}/{1}  {2,-12} {3}' -f ($i + 1), $Keys.Count, $k.Name, $k.Where)
        if ($k.Name -eq 'SIDE BUTTON') { Write-Host '       Nothing happens? Press S on the PC to skip it.' -ForegroundColor Yellow }
        $p = Wait-Press
        if ($p -is [string]) {
            if ($p -eq 'F') { Show-Key $k '39E7' 'FFFF'; break }
            if ($p -eq 'S') { Show-Key $k '18C3' '8410'; Say "       skipped $($k.Name)" 'Yellow'; $map.Remove($k.Name); $i++ }
            if ($p -eq 'B') {
                Show-Key $k '39E7' 'FFFF'
                if ($i -gt 0) { $i-- }
                $map.Remove($Keys[$i].Name)
                Say "       back to $($Keys[$i].Name)" 'Yellow'
            }
            Show-Line 294 '' 2 '0000'
            $repeat = ''
            continue
        }
        # Is this really the key that was asked for?
        $id = $p[0]
        $other = ''
        foreach ($n in @($map.Keys)) { if ($n -ne $k.Name -and $map[$n] -contains $id) { $other = $n } }
        foreach ($n in $PhoneKeys.Keys) { if ($n -ne $k.Name -and $PhoneKeys[$n] -eq $id) { $other = $n } }
        if ($id -eq $PowerKey -and $k.Name -ne 'RED END') { $other = 'RED END' }
        if ($other -and $repeat -ne "$id") {
            Say "       That looked like $other. Press $($k.Name) once more." 'Yellow'
            Write-Log ('KEY {0}: saw {1}' -f $k.Name, ($p -join ','))
            Show-Line 294 "NOT $other" 2 'FD20'
            $repeat = "$id"
            Wait-Release
            continue
        }
        $repeat = ''
        $map[$k.Name] = @($p)
        $note = ''
        if ($PhoneKeys.ContainsKey($k.Name) -and $PhoneKeys[$k.Name] -ne $id) { $note = ' (not as in the firmware)' }
        Say ('       got it: {0} = {1}{2}' -f $k.Name, ($p -join ','), $note) 'Green'
        Show-Key $k '2589' 'FFFF'
        Show-Line 294 'GOT IT' 2 '07E0'
        Save-KeyMap $map $false
        Wait-Release
        $i++
    }
    Save-KeyMap $map $true
    Say "Keys saved: $($map.Count) of $($Keys.Count), in keymap.txt." 'Green'
    return $map
}

# ---- Snake -------------------------------------------------------------------

function Start-Snake([hashtable]$map) {
    # How far the chip counts in a millisecond, measured with the PC's clock.
    $sw = [Diagnostics.Stopwatch]::StartNew()
    [void](Invoke-Phone 13 (Get-BE '00000001')); $empty1 = $sw.Elapsed.TotalMilliseconds
    $sw.Restart()
    [void](Invoke-Phone 13 (Get-BE '003D0900')); $ms = $sw.Elapsed.TotalMilliseconds - $empty1
    # In steps of 16, so that it fits in two bytes.
    $loops = [int][Math]::Max(1, [Math]::Min(65535, 250000 / [Math]::Max(1, $ms)))
    Write-Log ('speed: {0:N1} ms for 4 million loops' -f $ms)

    # What each key does: 0 up, 1 right, 2 down, 3 left, 4 play, 5 pause, 6 stop.
    # A skipped key gets the number from the phone's own table.
    $table = ''
    foreach ($a in @(@(0,'UP'), @(0,'2'), @(1,'RIGHT'), @(1,'6'), @(2,'DOWN'), @(2,'8'), @(3,'LEFT'), @(3,'4'),
                     @(4,'OK'), @(4,'5'), @(4,'GREEN CALL'), @(5,'0'), @(5,'MENU'), @(6,'RED END'))) {
        $ids = @()
        if ($map.ContainsKey($a[1])) { $ids = @($map[$a[1]][0]) } elseif ($PhoneKeys.ContainsKey($a[1])) { $ids = @($PhoneKeys[$a[1]]) }
        if ($a[0] -eq 6) { $ids = @($ids + 10 + $PowerKey | Select-Object -Unique) }
        foreach ($id in $ids) {
            $level = ($script:rest[$id -shr 4] -shr ($id -band 15)) -band 1
            $table += '{0:X2}{1:X4}' -f $a[0], ($id + 32768 * $level)
        }
    }

    $best = 0
    if (Test-Path $BestFile) { $best = [int]([string](Get-Content $BestFile)).Trim() }
    $offset = 0; $clock = 0
    if ($script:outerOk) {
        $offset = Get-ClockOffset
        if ($offset -ge 0) { $clock = 1 } else { $offset = 0 }
    }
    Send-Packet 14 (Get-BE ('{0:X4}{1:X4}{2:X4}{3:X2}{4:X2}{5:X4}{6}' -f $loops, (Get-Random -Maximum 65536), $best, $script:speed, $clock, $offset, $table))
    Say 'SNAKE is on the phone now. It runs there by itself, the PC only waits.' 'Green'
    Write-Host '  Steer:  arrow keys, or 2, 4, 6 and 8'
    Write-Host '  Play:   OK or 5          Pause: 0 or the menu key'
    Write-Host '  Stop:   SHORT press on the red key'
    Write-Host '  If the phone stops reacting, press Q on the PC.' -ForegroundColor Yellow
    $script:sp.ReadTimeout = 300
    while ($true) {
        try { $first = $script:sp.ReadByte() }
        catch {
            if ($_.Exception.GetBaseException() -isnot [TimeoutException]) { throw }
            $first = -1
        }
        if ($first -ge 0) { break }
        if ((Get-PcKey) -eq 'Q') { throw 'Stopped with Q on the PC.' }
        if (-not $Port -and [IO.Ports.SerialPort]::GetPortNames() -notcontains $script:sp.PortName) { throw 'The cable was unplugged.' }
    }
    $script:sp.ReadTimeout = 15000
    $status = (Read-Bytes 1)[0]
    if ($first -ne 14 -or $status -ne 0) { throw "The game gave an unexpected answer ($first, $status)." }
    $r = Read-Bytes 5
    $script:speed = [int]$r[4]
    Set-Content -Path $BestFile -Value (256 * $r[0] + $r[1]) -Encoding ASCII
    $script:lastMinute = ''
    Say ('Last score {0}, best score {1}.' -f (256 * $r[2] + $r[3]), (256 * $r[0] + $r[1])) 'Green'
}

function Show-Welcome {
    Show-Box 0 0 240 320 '0000'
    Show-RoundBox 20 60 200 120 14 '2A45' '0000'
    Show-Centred 0 240 84 'HELLO' 5 'FE60' '2A45'
    Show-Centred 0 240 140 'IT WORKS' 3 'FFFF' '2A45'
    $colors = 'E8E4','FE60','3DA6','43BD','FFFF'
    for ($i = 0; $i -lt 5; $i++) { Show-RoundBox (22 + 41 * $i) 220 32 32 16 $colors[$i] '0000' }
}

# ---- Main -------------------------------------------------------------------

$code = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'payload.bin'))

Write-Host ''
Write-Host 'SCREENS, KEYS AND SNAKE (version 3)' -ForegroundColor Cyan
Write-Host 'This does not write to the phone''s storage. It is undone by taking the battery out.'
Write-Host ''
Write-Host 'What can go wrong:' -ForegroundColor Yellow
Write-Host ' - Most likely: a black screen or a frozen phone. Battery out for 10 seconds fixes that.'
Write-Host ' - Unlikely: a wrong pin or light setting could stress a screen or its light. The values'
Write-Host '   are this phone''s own, the light stays low, and voltages are not touched.'
Write-Host ' - If the phone gets hot or smells: unplug it and take the battery out at once.'
Write-Host ''
if ((Wait-PcKey 'Press ENTER to go on, or Q to stop.' @('ENTER','Q')) -eq 'Q') { Say 'Nothing was done.'; exit 0 }

$tried = @()
if (Test-Path $TriedFile) {
    $tried = @(Get-Content $TriedFile | Where-Object { $_ })
    if ($tried.Count -ge $ClockWays.Count) { $tried = @() }
}

Write-Host ''
Write-Host '1. Unplug the cable. Phone off (battery out for 10 seconds, then back in).'
Write-Host '2. Plug the cable in. My phone needs no key; if yours does, hold it.'
Write-Host '3. Leave the cable alone until this window says CONNECTED.'
Write-Host "Waiting up to $WaitSeconds seconds..."

if (-not (Open-Phone $WaitSeconds)) {
    Say 'RESULT: no connection.' 'Yellow'
    exit 1
}

$result = 0
$stage = 'program'
$script:speed = 3
$screenOk = $false
try {
    Start-Program
    Say 'CONNECTED. The program is running. Leave the cable alone.' 'Green'
    Write-Registers 'at start'

    $way = $null
    foreach ($w in $ClockWays) {
        if ($tried -contains $w.Name) { continue }
        # Written down first, so a new run does not repeat a way that froze.
        $tried += $w.Name
        Set-Content -Path $TriedFile -Value $tried -Encoding ASCII
        $works = $false
        try {
            if (-not $script:running) {
                $stage = 'program'
                if (-not (Open-Phone 15)) {
                    Say 'The phone did not restart by itself. Unplug it, take the battery out for 10 seconds,' 'Yellow'
                    Say 'put it back and plug the cable in again.' 'Yellow'
                    if (-not (Open-Phone $WaitSeconds)) { throw 'No connection. Start this again to go on from here.' }
                }
                Start-Program
            }
            $stage = "clock $($w.Name)"
            Say "Starting the screens, way $($tried.Count) of $($ClockWays.Count)..."
            $script:sp.ReadTimeout = 2000
            Set-SelfRestart $true
            Start-Clock $w
            $stage = "pins, $($w.Name)"
            Set-Pins
            $stage = "screen, $($w.Name)"
            $works = Start-Screen $w.Source
            Set-SelfRestart $false
        } catch {
            if ($stage -eq 'program') { throw }
            Say "Frozen at '$stage'. I will try another way." 'Yellow'
            Write-Log $_.Exception.Message
            Close-Phone
            continue
        }
        if ($works) { $way = $w; Say 'The screen part of the chip answers.' 'Green'; break }
        Say 'No clock for the screen this way.'
    }

    if (-not $script:running) {
        $stage = 'program'
        Say 'Connecting once more for the keys.'
        if (-not (Open-Phone 15)) {
            Say 'Unplug the phone, take the battery out for 10 seconds, put it back and plug in.' 'Yellow'
            if (-not (Open-Phone $WaitSeconds)) { throw 'No connection.' }
        }
        Start-Program
        Set-Pins
    }
    $script:sp.ReadTimeout = 15000
    # The keypad mode of the phone's own firmware.
    Write-Reg 'A00D0018' 0x200 16
    Edit-Reg 'A00D0020' '0' '1' 16

    $stage = 'picture'
    if ($way) {
        foreach ($pace in 20, 100) {
            if ($pace -ne 20) { Set-Pace $pace; [void](Start-Screen $way.Source) }
            Show-Welcome
            Set-Light 3
            Write-Registers 'screen on'
            Say 'The program has what it needs.' 'Green'
            if ((Wait-PcKey 'Does the big inner screen show IT WORKS? Press Y or N on the PC.' @('Y','N')) -eq 'Y') { $screenOk = $true; break }
        }
        # This way worked, so the next run starts with it again.
        if ($screenOk) { Remove-Item $TriedFile -ErrorAction SilentlyContinue }
        $stage = 'outer screen'
        if ($screenOk) { Test-Outer $way.Source; Show-Welcome }
    } else {
        Say 'The program has what it needs.' 'Green'
        Say 'No way to start the screens worked. The keys can still be set.' 'Yellow'
    }

    $stage = 'keys'
    Say 'Do not touch the phone''s keys for 2 seconds.' 'Cyan'
    Set-Rest
    $map = Read-KeyMap
    if ($map) {
        Say "Your saved keys are loaded ($($map.Count) keys)." 'Green'
        if ((Wait-PcKey 'Press ENTER to use them, or K to set the keys again.' @('ENTER','K')) -eq 'K') { $map = $null }
    }
    if (-not $map) { $map = Set-KeyMap }

    if ($screenOk) {
        while ($true) {
            $stage = 'snake'
            Start-Snake $map
            Show-Welcome
            $a = Wait-PcKey 'ENTER = back to Snake    K = set the keys again    Q = finish' @('ENTER','K','Q')
            if ($a -eq 'Q') { break }
            if ($a -eq 'K') { $stage = 'keys'; $map = Set-KeyMap }
        }
    }
    Remove-Item $TriedFile -ErrorAction SilentlyContinue
    Say 'FINISHED.' 'Green'
} catch {
    if ($stage -eq 'snake') {
        Say "The game ended without a score: $($_.Exception.Message) Your keys are saved." 'Yellow'
        $script:running = $false        # do not send it anything more
    } else {
        Say "Stopped at the step '$stage': $($_.Exception.Message)" 'Red'
    }
    $result = 4
} finally {
    if ($script:running) { try { Set-Light 0 } catch { } }
    Close-Phone
}
Write-Host ''
Write-Host 'Unplug the cable, take the battery out for 10 seconds, then start the phone normally.'
Write-Host "The result is saved in $LogFile"
exit $result
