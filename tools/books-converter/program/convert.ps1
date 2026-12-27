# Makes phone files from the books and manga in this folder, and copies them to the memory card.
# The work is done by convert.cs, which Windows compiles itself each time (takes a few seconds).
$ErrorActionPreference = 'Stop'
try { [Console]::OutputEncoding = [Text.Encoding]::UTF8 } catch { }
$code = 2
try {
    Write-Host 'Getting ready...'
    Add-Type -AssemblyName System.Drawing, PresentationCore
    Add-Type -Path (Join-Path $PSScriptRoot 'convert.cs') -IgnoreWarnings -ReferencedAssemblies @(
        'System', 'System.Core', 'System.Drawing', 'System.IO.Compression', 'System.IO.Compression.FileSystem')
    $code = [PhoneReader.Program]::Run((Split-Path $PSScriptRoot), [string[]]@($args), '')
} catch {
    Write-Host ''
    Write-Host 'SOMETHING WENT WRONG. Please send a photo of this window.' -ForegroundColor Red
    Write-Host ($_ | Out-String)
}
exit $code
