param([string]$InstallDirectory = 'C:\ProgramData\vstplugins')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$destination = [IO.Path]::GetFullPath($InstallDirectory)
$bundles = @(
    @{ Source = 'build\VST3\Debug\Cutter.vst3'; Name = 'DebugCutter.vst3' },
    @{ Source = 'build\VST3\Release\Cutter.vst3'; Name = 'Cutter.vst3' }
)
# Verify both builds before changing installed bundles.
foreach ($bundle in $bundles) {
    $bundle.Source = Join-Path $projectRoot $bundle.Source
    if (-not (Test-Path -LiteralPath $bundle.Source -PathType Container)) {
        throw "Build bundle missing: $($bundle.Source). Run build.bat first."
    }
    foreach ($required in @('Contents\x86_64-win\Cutter.vst3', 'Contents\Resources\cutter.uidesc', 'Contents\Resources\logo_strip.png')) {
        if (-not (Test-Path -LiteralPath (Join-Path $bundle.Source $required) -PathType Leaf)) {
            throw "Incomplete build bundle: $($bundle.Source) is missing $required. Run build.bat first."
        }
    }
}
New-Item -ItemType Directory -Force -Path $destination | Out-Null
foreach ($bundle in $bundles) {
    $target = [IO.Path]::GetFullPath((Join-Path $destination $bundle.Name))
    if ([IO.Path]::GetDirectoryName($target) -ne [IO.Path]::GetFullPath($destination)) {
        throw "Invalid installation target: $target"
    }
    if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Recurse -Force }
    # Assemble only the canonical binary and runtime resources. This excludes
    # stale build products and gives Debug a correctly named inner binary.
    $binaryDirectory = Join-Path $target 'Contents\x86_64-win'
    New-Item -ItemType Directory -Force -Path $binaryDirectory | Out-Null
    Copy-Item -LiteralPath (Join-Path $bundle.Source 'Contents\x86_64-win\Cutter.vst3') -Destination (Join-Path $binaryDirectory $bundle.Name)
    Copy-Item -LiteralPath (Join-Path $bundle.Source 'Contents\Resources') -Destination (Join-Path $target 'Contents\Resources') -Recurse
    Write-Output "Installed $target"
}
