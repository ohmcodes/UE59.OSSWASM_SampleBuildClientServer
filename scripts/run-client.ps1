# Starts the packaged Windows client in a window. It never connects by itself: press the number keys (see docs/test-keys.md).
#   ./scripts/run-client.ps1 [-Instance 2]
#   ./scripts/run-client.ps1 -BackendUrl https://ossb.ohmcodes.com -GameId g_xxxxxxxxxxxx [-BuildKey oss_bld_...]
# Without -BackendUrl the client uses $env:OSSWASM_BACKEND_URL or http://localhost:3000 (this overrides the ini). GameId / BuildKey are optional: without them the packaged Config/DefaultGame.ini values apply.
# They are public values, never put a server key here.
param(
    [int]$Instance = 1,
    [string]$BackendUrl,
    [string]$GameId,
    [string]$BuildKey
)
. "$PSScriptRoot\config.ps1"
if ($PSBoundParameters.ContainsKey("BackendUrl")) { $BackendUrl = $PSBoundParameters["BackendUrl"] }

$exe = Get-ChildItem (Join-Path $PackageDir "Windows") -Filter "$ProjectName.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $exe) { Write-Error "No packaged client in $PackageDir\Windows. Run ./scripts/package.ps1 first."; exit 1 }

$log = "WasmOssClient_$Instance.log"
$clientArgs = @("-windowed", "-resx=1280", "-resy=720", "-log", "-WasmOssBackendUrl=$BackendUrl", "-ABSLOG=`"$(Join-Path $OutDir $log)`"")
if ($GameId)   { $clientArgs += "-WasmOssGameId=$GameId" }
if ($BuildKey) { $clientArgs += "-WasmOssBuildKey=$BuildKey" }
if ($Instance -gt 1) { $clientArgs += "-WasmOssGuestSuffix=$Instance" }  # a different guest player per local client
Start-Process -FilePath $exe.FullName -ArgumentList $clientArgs
Write-Host "Client log: $(Join-Path $OutDir $log)"
