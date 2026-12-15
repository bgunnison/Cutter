$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$bundle = Join-Path $projectRoot 'build\VST3\Release\Cutter.vst3'
if (-not (Test-Path -LiteralPath $bundle)) { throw 'Release bundle missing. Run build.bat first.' }
$zip = Join-Path $projectRoot 'Cutter.vst3.zip'
Compress-Archive -LiteralPath $bundle -DestinationPath $zip -Force
Write-Output "Packaged $zip"
