# Tidies the Nokia folder, once. It only moves folders and files inside this one folder.
# Nothing is deleted, written over, opened or changed. archive\WHAT-MOVED.txt says what went where.
# It stays away from phone-backup, finished-9.1, internet, project and Books and manga.
param([Parameter(Mandatory = $true)][string]$Root)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path $Root).Path
$archive = Join-Path $Root 'archive'
$list = Join-Path $archive 'WHAT-MOVED.txt'
$tools = 'nokia-tools'

# from, to. The first one is in use, so it goes to the front; the rest is old.
$moves = @(
    @("$tools/phone-menu", 'phone-menu'),
    @('bluetooth-test', 'archive/bluetooth-test'),
    @('firmware-only', 'archive/firmware-only'),
    @('looks', 'archive/first look drafts'),
    @('050100233400.wav', 'archive/voice recordings/050100233400.wav'),
    @('050100235300.wav', 'archive/voice recordings/050100235300.wav'),
    @($tools, 'archive/old tools')
)

function Get-Place([string]$part) { return Join-Path $Root $part.Replace('/', [string][IO.Path]::DirectorySeparatorChar) }

$later = 0; $done = 0
foreach ($m in $moves) {
    $from = Get-Place $m[0]; $to = Get-Place $m[1]
    if (-not (Test-Path -LiteralPath $from)) { continue }
    if ($m[0] -eq $tools -and (Test-Path -LiteralPath (Get-Place "$tools/phone-menu"))) { $later++; continue }
    if (Test-Path -LiteralPath $to) { Write-Host "  $($m[1]) is there already, so $($m[0]) stays where it is."; $later++; continue }
    try {
        [void][IO.Directory]::CreateDirectory((Split-Path $to))
        # Move on the same drive only changes the name: all of it moves, or nothing.
        if (Test-Path -LiteralPath $from -PathType Container) { [IO.Directory]::Move($from, $to) } else { [IO.File]::Move($from, $to) }
        $done++
        [void][IO.Directory]::CreateDirectory($archive)
        if (-not (Test-Path -LiteralPath $list)) {
            Set-Content -LiteralPath $list -Encoding ASCII -Value @(
                'Old things that are not needed for everyday use. Nothing was deleted.'
                'To undo a move, put it back in the place on the left.'
                '')
        }
        Add-Content -LiteralPath $list -Encoding ASCII -Value ('{0:yyyy-MM-dd HH:mm}  {1}  ->  {2}' -f (Get-Date), $m[0].Replace('/', '\'), $m[1].Replace('/', '\'))
    } catch {
        Write-Host "  $($m[0]) is in use and stays where it is for now."; $later++
    }
}
if ($done) { Write-Host "  The folder is tidy now: $done old or moved things. See archive\WHAT-MOVED.txt." -ForegroundColor Green }
