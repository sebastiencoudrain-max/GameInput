[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Destination)
$ErrorActionPreference = 'Stop'
$version = '4.1.324'
$directory = (New-Item -ItemType Directory -Force -Path $Destination).FullName
& nuget.exe install Microsoft.GameInput -Version $version -Source https://api.nuget.org/v3/index.json -OutputDirectory $directory -NonInteractive -DirectDownload | Out-Host
if ($LASTEXITCODE -ne 0) { throw 'SDK acquisition failed' }
$package = Join-Path $directory "Microsoft.GameInput.$version"
$headers = @(Get-ChildItem -LiteralPath $package -Recurse -File -Filter GameInput.h |
    Where-Object { $_.Directory.Name -ieq 'v1' })
if ($headers.Count -eq 0) { throw 'Missing archived v1 header' }
$hashes = @($headers | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash } | Select-Object -Unique)
if ($hashes.Count -ne 1) { throw 'Ambiguous v1 SDK header versions' }
$header = $headers | Sort-Object FullName | Select-Object -First 1
Write-Host "Microsoft.GameInput $version v1 SHA256: $($hashes[0])"
# Output the include root, not the v1 subdirectory. No runtime is linked.
$header.Directory.Parent.FullName
