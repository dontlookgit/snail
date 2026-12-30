param(
    [string]$BuildDir = "build/release",
    [string]$Stage = "dist/snail-windows-x64"
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
Set-Location $root

$bin = Join-Path $root (Join-Path $BuildDir "bin")
$frontend = Join-Path $bin "snail.exe"
$engine = Join-Path $bin "snail-engine.exe"
foreach ($file in @($frontend, $engine)) {
    if (-not (Test-Path -LiteralPath $file)) {
        throw "Missing build artifact: $file. Build Release first."
    }
}

$windeployqt = Get-Command windeployqt6.exe -ErrorAction SilentlyContinue
if (-not $windeployqt) { $windeployqt = Get-Command windeployqt.exe -ErrorAction SilentlyContinue }
if (-not $windeployqt) {
    $fallback = "C:\msys64\ucrt64\bin\windeployqt6.exe"
    if (Test-Path -LiteralPath $fallback) {
        $windeployqt = [pscustomobject]@{ Source = $fallback }
    } else {
        throw "windeployqt was not found. Run this from an MSYS2 UCRT64 shell or add Qt's bin directory to PATH."
    }
}
$qtBin = Split-Path -Parent $windeployqt.Source
$env:PATH = "$qtBin;$env:PATH"

$stagePath = Join-Path $root $Stage
if (Test-Path -LiteralPath $stagePath) {
    Remove-Item -LiteralPath $stagePath -Recurse -Force
}
New-Item -ItemType Directory -Path $stagePath -Force | Out-Null
Copy-Item -LiteralPath $frontend -Destination $stagePath
Copy-Item -LiteralPath $engine -Destination $stagePath
Copy-Item -LiteralPath (Join-Path $root "LICENSE") -Destination $stagePath
Copy-Item -LiteralPath (Join-Path $root "THIRD_PARTY_NOTICES.md") -Destination $stagePath
Copy-Item -LiteralPath (Join-Path $root "README.md") -Destination (Join-Path $stagePath "README.md")

Write-Host "Deploying Qt runtime, WebEngine and MinGW runtime into $stagePath ..."
# windeployqt writes benign warnings to stderr; keep them from aborting the
# script under ErrorActionPreference=Stop and inspect its exit code afterwards.
$previousErrorAction = $ErrorActionPreference
$ErrorActionPreference = "Continue"
$deployOutput = & $windeployqt.Source --release --compiler-runtime --no-translations --no-opengl-sw `
    --no-system-d3d-compiler --no-system-dxc-compiler (Join-Path $stagePath "snail.exe") 2>&1
$deployExit = $LASTEXITCODE
$ErrorActionPreference = $previousErrorAction
$deployOutput | Select-Object -Last 4 | ForEach-Object { Write-Host "  $_" }

# Some MSYS2 Qt packages omit icudtl.dat (Qt 6.12 links ICU differently) while
# windeployqt still tries to copy it and exits 1 after deploying the DLLs and
# QtWebEngineProcess. Finish the WebEngine payload explicitly from the Qt tree.
$qtPrefix = Split-Path -Parent $qtBin
$qtResources = Join-Path $qtPrefix "share\qt6\resources"
$qtLocales = Join-Path $qtPrefix "share\qt6\translations\qtwebengine_locales"
$qtProcess = Join-Path $qtPrefix "share\qt6\bin\QtWebEngineProcess.exe"
# Qt 6.12's deployment layout resolves WebEngine data under share/qt6. Copy the
# same layout as the build machine as well as the flat/root copies windeployqt
# makes for older versions.
$stageShareQt = Join-Path $stagePath "share\qt6"
if (Test-Path -LiteralPath $qtProcess) {
    Copy-Item -LiteralPath $qtProcess -Destination $stagePath -Force
    $binOut = Join-Path $stageShareQt "bin"
    New-Item -ItemType Directory -Path $binOut -Force | Out-Null
    Copy-Item -LiteralPath $qtProcess -Destination $binOut -Force
}
if (Test-Path -LiteralPath $qtResources) {
    foreach ($resourcesOut in @((Join-Path $stagePath "resources"), (Join-Path $stageShareQt "resources"))) {
        New-Item -ItemType Directory -Path $resourcesOut -Force | Out-Null
        Copy-Item -Path (Join-Path $qtResources "*") -Destination $resourcesOut -Recurse -Force
    }
}
if (Test-Path -LiteralPath $qtLocales) {
    foreach ($localesOut in @((Join-Path $stagePath "translations\qtwebengine_locales"), (Join-Path $stageShareQt "translations\qtwebengine_locales"))) {
        New-Item -ItemType Directory -Path $localesOut -Force | Out-Null
        Copy-Item -Path (Join-Path $qtLocales "*") -Destination $localesOut -Recurse -Force
    }
}

$required = @(
    "snail.exe", "snail-engine.exe", "Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll",
    "Qt6Network.dll", "Qt6WebEngineCore.dll", "Qt6WebEngineWidgets.dll",
    "QtWebEngineProcess.exe", "libqt6keychain.dll", "libstdc++-6.dll",
    "platforms\qwindows.dll", "share\qt6\resources\qtwebengine_resources.pak",
    "share\qt6\resources\v8_context_snapshot.bin", "share\qt6\bin\QtWebEngineProcess.exe"
)
$missing = @()
foreach ($rel in $required) {
    if (-not (Test-Path -LiteralPath (Join-Path $stagePath $rel))) { $missing += $rel }
}
if ($missing.Count -gt 0) {
    throw "Deployment is incomplete (windeployqt exit $deployExit). Missing: $($missing -join ', ')"
}
if ($deployExit -ne 0) {
    Write-Warning "windeployqt exited $deployExit (MSYS2 icudtl.dat packaging quirk); required runtime files were verified and WebEngine resources were copied manually."
}

$zip = Join-Path $root "dist\snail-windows-x64.zip"
if (Test-Path -LiteralPath $zip) {
    Remove-Item -LiteralPath $zip -Force
}
Compress-Archive -Path (Join-Path $stagePath "*") -DestinationPath $zip -CompressionLevel Optimal
$sizeMb = [math]::Round((Get-Item -LiteralPath $zip).Length / 1MB, 1)
Write-Host "Packaged: $zip ($sizeMb MB)"
