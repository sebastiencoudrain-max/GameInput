[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$DllPath,
    [Parameter(Mandatory = $true)][string]$ReportDirectory
)

$ErrorActionPreference = 'Stop'
$dll = Get-Item -LiteralPath $DllPath
$dumpbin = (Get-Command dumpbin.exe -ErrorAction Stop).Source
New-Item -ItemType Directory -Force -Path $ReportDirectory | Out-Null

# /IMPORTS includes direct and delay-loaded imports; retain the raw report.
$raw = @(& $dumpbin /nologo /imports $dll.FullName 2>&1)
if ($LASTEXITCODE -ne 0) { throw "dumpbin /imports failed: $($raw -join ' ')" }
$rawText = $raw -join [Environment]::NewLine
$rawText | Set-Content -Encoding utf8 (Join-Path $ReportDirectory 'IMPORTS.txt')

# A DLL import descriptor is printed as an indented, standalone DLL name.
# Exclude the "Dump of file ..." header and individual imported symbols.
$imports = @([regex]::Matches($rawText, '(?im)^[ \t]+([a-z0-9_.-]+\.dll)[ \t]*\r?$') |
    ForEach-Object { $_.Groups[1].Value.ToUpperInvariant() } |
    Sort-Object -Unique)

# Strict baseline for the XInput build. New names require review, even if they
# are Windows system libraries. The first /MT build must confirm this baseline.
$allowed = @('KERNEL32.DLL', 'XINPUT1_4.DLL')
$unexpected = @($imports | Where-Object { $_ -notin $allowed })
$missing = @($allowed | Where-Object { $_ -notin $imports })
$dynamicCrt = @($imports | Where-Object {
    $_ -match '^(MSVCP|MSVCR|VCRUNTIME|CONCRT|VCOMP|UCRTBASE|API-MS-WIN-CRT-|EXT-MS-WIN-CRT-)'
})

$report = @(
    'GameInput2XInput - PE import audit'
    "File: $($dll.Name)"
    "Size: $($dll.Length) bytes"
    'Scope: direct and delay-loaded PE imports; not transitive or dynamically resolved libraries.'
    ''
    "Detected DLLs ($($imports.Count)):"
) + $imports + @(
    ''
    "Expected baseline: $($allowed -join ', ')"
    "Unexpected imports: $($unexpected -join ', ')"
    "Missing expected imports: $($missing -join ', ')"
    "Dynamic CRT imports: $($dynamicCrt -join ', ')"
)
$ok = ($imports.Count -gt 0 -and $unexpected.Count -eq 0 -and $missing.Count -eq 0 -and $dynamicCrt.Count -eq 0)
$report += "Result: $(if ($ok) { 'PASS' } else { 'FAIL - review the import table' })"
$report | Set-Content -Encoding ascii (Join-Path $ReportDirectory 'DEPENDENCIES.txt')
$report | ForEach-Object { Write-Host $_ }
if (-not $ok) { throw 'Unexpected PE import table. Review IMPORTS.txt before changing the allowlist.' }
