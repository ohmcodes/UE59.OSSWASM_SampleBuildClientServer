# Starts the packaged dedicated server in its own window. It registers with the backend and shows up in the server list.
#   ./scripts/run-server.ps1                    -> port 7777, "Local 1", backend http://localhost:3000 (or $env:OSSWASM_BACKEND_URL), game id "default"
#   ./scripts/run-server.ps1 -Port 7778 -Name "Local 2"
#   ./scripts/run-server.ps1 -Port 7779 -Private        -> not in the server list; join with the invite code in its log
#   $env:OSSWASM_SERVER_KEY = "<server key from the developer portal>"      # never written to a file, never on the command line
#   ./scripts/run-server.ps1 -BackendUrl https://ossb.ohmcodes.com -GameId g_xxxxxxxxxxxx [-BuildKey oss_bld_...] -PublicAddress <public ip>:7777
# The server key is read from $env:OSSWASM_SERVER_KEY and handed to the server through its environment, so it does not
# appear in the process arguments, in this script's output or in any log. Without it only the backend's development key
# for game id "default" works (self-hosted backend); for any other game id the script stops.
param(
    [int]$Port = 7777,
    [string]$Name = "Local $Port",
    [string]$PublicAddress = "127.0.0.1:$Port",
    [string]$BackendUrl,
    [string]$GameId,
    [string]$BuildKey,
    [switch]$Private
)
. "$PSScriptRoot\config.ps1"   # sets $BackendUrl default from OSSWASM_BACKEND_URL; the parameter below wins
if ($PSBoundParameters.ContainsKey("BackendUrl")) { $BackendUrl = $PSBoundParameters["BackendUrl"] }

$exe = Get-ChildItem (Join-Path $PackageDir "WindowsServer") -Recurse -Filter "${ProjectName}Server*.exe" -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match "\Binaries\Win64\\" -or $_.DirectoryName -eq (Join-Path $PackageDir "WindowsServer") } | Select-Object -First 1
if (-not $exe) { Write-Error "No packaged server in $PackageDir\WindowsServer. Run ./scripts/package.ps1 first."; exit 1 }

if (-not $env:OSSWASM_SERVER_KEY) {
    if ($GameId -and $GameId -ne "default") {
        Write-Error "Set `$env:OSSWASM_SERVER_KEY to the server key of game $GameId first (developer portal). It is never stored by this script."
        exit 1
    }
    # Self-hosted default game only: the backend's built-in development key (not a secret).
    $env:OSSWASM_SERVER_KEY = "dev-server-key"
}

$log = "WasmOssServer_$Port.log"
$serverArgs = @("-log", "-port=$Port", "-WasmOssBackendUrl=$BackendUrl",
    "-WasmOssPublicAddress=$PublicAddress", "-WasmOssServerName=`"$Name`"", "-ABSLOG=`"$(Join-Path $OutDir $log)`"")
if ($GameId)   { $serverArgs += "-WasmOssGameId=$GameId" }
if ($BuildKey) { $serverArgs += "-WasmOssBuildKey=$BuildKey" }   # public identifier of the build, not a secret
if ($Private)  { $serverArgs += "-WasmOssPrivate" }
Write-Host "Starting $($exe.FullName) $($serverArgs -join ' ')  (server key: from environment, hidden)"
Start-Process -FilePath $exe.FullName -ArgumentList $serverArgs
Write-Host "Server log: $(Join-Path $OutDir $log)"
