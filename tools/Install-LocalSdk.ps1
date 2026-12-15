param(
 [Parameter(Mandatory=$true)][string]$Lib,
 [Parameter(Mandatory=$true)][string]$App
)
$ErrorActionPreference='Stop'
if (!(Test-Path -LiteralPath (Join-Path $App 'OpenDMXBridge.exe'))) { throw 'Choose the directory containing OpenDMXBridge.exe' }
$hash=(Get-FileHash -LiteralPath (Join-Path $Lib 'DevKit.dll')).Hash
if ($hash -ne '7C09B1BEC07395BBFD0931947E1DBBBB250CE5502A4776E3C0CA3A30B3A6EFE8') { throw 'Expected DevKit Windows 2026.11.12 x64' }
$dest=Join-Path $App 'sdk'
if (Test-Path -LiteralPath $dest) { throw 'sdk already exists. Check its contents manually.' }
$files='DevKit.dll','Qt6Core.dll','Qt6Gui.dll','Qt6Network.dll','Qt6Widgets.dll','Qt6Xml.dll','libusb-1.0.dll','libgcc_s_seh-1.dll','libstdc++-6.dll','libwinpthread-1.dll','LICENSE-libusb.txt'
foreach ($file in $files) {
 if (!(Test-Path -LiteralPath (Join-Path $Lib $file))) { throw "Missing $file" }
}
New-Item -ItemType Directory -Path $dest | Out-Null
foreach ($file in $files) { Copy-Item -LiteralPath (Join-Path $Lib $file) -Destination $dest }
Write-Output 'Local SDK copied. Drivers unchanged.'
