# Packages the game with the source engine (BuildCookRun). Output goes to Packaged\<Platform>.
# Summary: scripts/out/package-*.summary.txt; full log next to it.
#   ./scripts/package.ps1                       -> Windows client + WindowsServer (Development)
#   ./scripts/package.ps1 -What Server          -> WindowsServer only
#   ./scripts/package.ps1 -What Client          -> Windows client only
#   ./scripts/package.ps1 -What Client -ClientPlatform Wasm   -> web client
#   ./scripts/package.ps1 -What Server -ServerPlatform Linux  -> LinuxServer (needs the cross-compile toolchain)
param(
    [ValidateSet("Both", "Client", "Server")] [string]$What = "Both",
    [string]$ClientPlatform = "Win64",
    [ValidateSet("Win64", "Linux")] [string]$ServerPlatform = "Win64",
    [string]$Configuration = "Development"
)
. "$PSScriptRoot\config.ps1"

$uatArgs = @(
    "BuildCookRun", "-project=$ProjectFile", "-unattended", "-utf8output", "-nop4",
    "-build", "-cook", "-iterate", "-stage", "-pak", "-archive", "-archivedirectory=$PackageDir"
)
if ($What -ne "Server") { $uatArgs += @("-platform=$ClientPlatform", "-clientconfig=$Configuration") }
if ($ClientPlatform -eq "Wasm") {
    # Web builds need IoStore containers and -package (writes wasm-manifest.json, wasm-cache.json and the .br copies).
    $uatArgs += @("-iostore", "-package", "-AdditionalCookerOptions=-unattended -nopause -nosplash -nullrhi")
    # Wasm archives the web site straight into -archivedirectory (and symbols into <dir>-Debug), so give it its own folder.
    $uatArgs = $uatArgs | ForEach-Object { if ($_ -like "-archivedirectory=*") { "-archivedirectory=$(Join-Path $PackageDir 'Wasm')" } else { $_ } }
    if (-not $env:WASM_EMSDK_ROOT) { $env:WASM_EMSDK_ROOT = [Environment]::GetEnvironmentVariable("WASM_EMSDK_ROOT", "User") }
    if (-not $env:WASM_EMSDK_ROOT) { Write-Error "WASM_EMSDK_ROOT is not set (emsdk 6.0.10). See guide 04."; exit 1 }
}
if ($What -ne "Client") {
    if ($ServerPlatform -eq "Linux") {
        if (-not $env:LINUX_MULTIARCH_ROOT) { $env:LINUX_MULTIARCH_ROOT = [Environment]::GetEnvironmentVariable("LINUX_MULTIARCH_ROOT", "Machine") }
        if (-not $env:LINUX_MULTIARCH_ROOT) { Write-Error "LINUX_MULTIARCH_ROOT is not set: install Epic's Linux cross-compile toolchain (v26_clang-20.1.8-rockylinux8)."; exit 1 }
    }
    $uatArgs += @("-server", "-serverplatform=$ServerPlatform", "-serverconfig=$Configuration")
}
if ($What -eq "Server") { $uatArgs += "-noclient" }

$name = "package-$What-$ClientPlatform".ToLower()
$log = Join-Path $OutDir "$name.log"
Write-Host "Packaging ($What, client platform $ClientPlatform) ... full log: $log"
$start = Get-Date
& (Join-Path $EngineRoot "Engine\Build\BatchFiles\RunUAT.bat") @uatArgs *> $log
$code = $LASTEXITCODE
Write-Host ("Took {0:N0} min" -f ((Get-Date) - $start).TotalMinutes)
if (-not (Write-BuildSummary $name $log $code)) { exit 1 }
Get-ChildItem $PackageDir -Directory -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "  output: $($_.FullName)" }
