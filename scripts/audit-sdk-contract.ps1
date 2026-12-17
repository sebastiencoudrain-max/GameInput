[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidateSet('x86','x64')][string]$Architecture,
    [Parameter(Mandatory=$true)][string]$ReportDirectory
)
$ErrorActionPreference = 'Stop'
$version = '4.1.324'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$report = (New-Item -ItemType Directory -Force -Path $ReportDirectory).FullName
if (-not $env:RUNNER_TEMP) { throw 'RUNNER_TEMP is required' }
$sdk = Join-Path $env:RUNNER_TEMP "gameinput-sdk-$version-$Architecture"
New-Item -ItemType Directory -Force -Path $sdk | Out-Null
$include = & (Join-Path $PSScriptRoot 'prepare-gameinput-sdk.ps1') -Destination $sdk
if ($env:GAMEINPUT_SDK_INCLUDE -and (Resolve-Path $env:GAMEINPUT_SDK_INCLUDE).Path -ne (Resolve-Path $include).Path) {
    throw 'Build SDK and audit SDK include roots differ'
}

$package = Join-Path $sdk "Microsoft.GameInput.$version"
function Find-VersionHeader([string]$api) {
    $headers = @(Get-ChildItem -LiteralPath $package -Recurse -File -Filter GameInput.h |
        Where-Object { $_.Directory.Name -ieq $api })
    if ($headers.Count -eq 0) { throw "Missing $api SDK header" }
    $hashes = @($headers | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash } | Select-Object -Unique)
    if ($hashes.Count -ne 1) { throw "Ambiguous $api SDK header versions" }
    return ($headers | Sort-Object FullName | Select-Object -First 1)
}

$v0 = Find-VersionHeader 'v0'
$v1 = Find-VersionHeader 'v1'
$local = Get-Item (Join-Path $root 'backends/xinput/integration/gameinput.h')
@("SDK package: Microsoft.GameInput $version", "Architecture: $Architecture",
  "Local header SHA256: $((Get-FileHash $local.FullName).Hash)",
  "SDK v0 SHA256: $((Get-FileHash $v0.FullName).Hash)",
  "SDK v1 SHA256: $((Get-FileHash $v1.FullName).Hash)") |
    Set-Content -Encoding ascii (Join-Path $report 'SDK.txt')

$src = Join-Path $root 'tests/backends/xinput/sdk_contract_probe.cpp'
$inventory = Join-Path $root 'scripts/audit-sdk-interfaces.py'
function Invoke-Probe([string]$name, [string]$header, [string[]]$defines) {
    $exe = Join-Path $sdk "$name.exe"
    $obj = Join-Path $sdk "$name.obj"
    $include = Split-Path -Parent $header
    # Compile three independent clients, without linking the Microsoft library.
    & cl.exe /nologo /EHsc /std:c++17 /MT "/I$include" "/I$(Split-Path -Parent $include)" @defines $src "/Fo$obj" "/Fe$exe"
    if ($LASTEXITCODE -ne 0) { throw "$name probe compilation failed" }
    & $exe | Set-Content -Encoding ascii (Join-Path $report "$name-types.txt")
    if ($LASTEXITCODE -ne 0) { throw "$name probe execution failed" }
    & python.exe $inventory $header | Set-Content -Encoding ascii (Join-Path $report "$name-slots.txt")
    if ($LASTEXITCODE -ne 0) { throw "$name slot inventory failed" }
}
Invoke-Probe 'local-v0' $local.FullName @('/DLOCAL_GAMEINPUT_V0')
Invoke-Probe 'sdk-v0' $v0.FullName @()
Invoke-Probe 'sdk-v1' $v1.FullName @('/DEXPECT_GAMEINPUT_V1')

# Fail the candidate if the measured v0 ABI diverges, while retaining the report.
$contractMatches = $true
foreach ($suffix in @('types','slots')) {
    $a = @(Get-Content (Join-Path $report "local-v0-$suffix.txt"))
    $b = @(Get-Content (Join-Path $report "sdk-v0-$suffix.txt"))
    $same = ($a -join "$([char]10)") -ceq ($b -join "$([char]10)")
    if ($same) {
        "Local vs official v0 ($suffix): MATCH" | Add-Content (Join-Path $report 'SDK.txt')
    } else {
        $contractMatches = $false
        "Local vs official v0 ($suffix): DIFFERENT - review required" | Add-Content (Join-Path $report 'SDK.txt')
        Compare-Object $a $b | Out-String | Set-Content (Join-Path $report "v0-$suffix-diff.txt")
    }
}
Get-ChildItem -LiteralPath $report -File | Sort-Object Name | ForEach-Object {
    Write-Host "=== $($_.Name) ==="
    Get-Content -LiteralPath $_.FullName
}

if (-not $contractMatches) { throw 'Measured v0 SDK contract differs from legacy header' }
