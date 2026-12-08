# Packs a packaged dedicated server into the .tar.gz the developer portal takes (Hosting tab). Debug symbols are left out.
#   ./scripts/pack-server.ps1                    -> Packaged\WindowsServer -> Packaged\WindowsServer.tar.gz
#   ./scripts/pack-server.ps1 -Platform Linux    -> Packaged\LinuxServer   -> Packaged\LinuxServer.tar.gz
param([ValidateSet("Windows", "Linux")] [string]$Platform = "Windows")
. "$PSScriptRoot\config.ps1"

$source = Join-Path $PackageDir "${Platform}Server"
if (-not (Test-Path $source)) { Write-Error "No packaged server in $source. Run ./scripts/package.ps1 -What Server first."; exit 1 }
$archive = Join-Path $PackageDir "${Platform}Server.tar.gz"
# Windows' own tar: Git's GNU tar would read "D:\..." as a remote host.
& "$env:SystemRoot\System32\tar.exe" -czf $archive --exclude=*.pdb --exclude=*.debug --exclude=*.sym --exclude=Saved -C $source .
if ($LASTEXITCODE -ne 0) { Write-Error "tar failed"; exit 1 }
Write-Host ("{0} ({1:N0} MB)" -f $archive, ((Get-Item $archive).Length / 1MB))
