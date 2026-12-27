param([int]$TestPort = 0, [string]$TestBrowser = '', [string]$TestMore = '', [int]$Rounds = -1, [switch]$SignIn)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path; $folder = Split-Path -Parent $here
$results = Join-Path $folder 'results'; [void][IO.Directory]::CreateDirectory($results)
$log = New-Object IO.StreamWriter (Join-Path $results ('browser-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '.txt'))
try {
    $src = 'Link.cs', 'Sound.cs', 'Mic.cs', 'Call.cs', 'Clean.cs', 'Ads.cs', 'Film.cs', 'Picture.cs', 'Browser.cs', 'Main.cs' | ForEach-Object { Join-Path $here $_ }
    if ($TestPort) { Add-Type -Path $src -IgnoreWarnings -CompilerOptions '-langversion:5' } else { Add-Type -Path $src -IgnoreWarnings }
    if ($TestPort) { $exe = $TestBrowser } else { $exe = [PhoneBrowser.Browser]::Find() }
    if (-not $exe) { throw 'No Edge or Chrome found on this PC.' }
    $data = Join-Path $folder 'browser-data'
    if ($SignIn) {
        Write-Host ''
        Write-Host '  A browser window opens. Sign in there (WhatsApp Web, Gmail, Instagram: one tab each), then close that window.'
        Write-Host '  It stays saved. Do this only once, or when a website asks again.'
        Write-Host '  (If the START window is open, close that one first.)'
        $t = Get-Date; [PhoneBrowser.Browser]::Visible($exe, $data, 'https://web.whatsapp.com" "https://mail.google.com" "https://www.instagram.com').WaitForExit()
        if (((Get-Date) - $t).TotalSeconds -lt 8) { [void](Read-Host '  When you have closed that window, press Enter here') }
        Write-Host ''; Write-Host '  Saved. Now open START.cmd.' -ForegroundColor Yellow
        return
    }
    $one = New-Object Threading.Mutex $false, 'NokiaInternet'
    $free = $true; try { $free = $one.WaitOne(0) } catch [Threading.AbandonedMutexException] { }
    if (-not $free) { throw 'START is open already. Use that window, or close it first.' }
    [PhoneBrowser.Program]::NoFreezing()
    if ($TestPort) { $waiter = New-Object PhoneBrowser.TcpWaiter $TestPort; $opener = $null }
    else { $waiter = New-Object PhoneBrowser.BluetoothWaiter; $opener = New-Object PhoneBrowser.BluetoothOpener }
    $prog = New-Object PhoneBrowser.Program $folder, $waiter, $opener, $exe, $TestMore, $log; $prog.TimePictures = [bool]$TestPort
    $prog.Run($Rounds)
}
catch {
    $e = $_.Exception; while ($e.InnerException) { $e = $e.InnerException }
    Write-Host ''; Write-Host ('  It did not work: ' + $e.Message) -ForegroundColor Red
    $log.WriteLine('stopped: ' + $e.ToString())
    if ($TestPort) { exit 1 }
}
finally { $log.Close() }
