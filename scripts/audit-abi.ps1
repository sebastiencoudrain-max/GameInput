[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$DllPath,
    [Parameter(Mandatory=$true)][ValidateSet('x86','x64')][string]$Architecture,
    [Parameter(Mandatory=$true)][string]$ReportDirectory
)
$ErrorActionPreference='Stop'
$dll=Get-Item -LiteralPath $DllPath
[byte[]]$bytes=[IO.File]::ReadAllBytes($dll.FullName)
if ($bytes.Length -lt 256 -or [BitConverter]::ToUInt16($bytes,0) -ne 0x5a4d) { throw 'Invalid DOS header' }
$pe=[BitConverter]::ToInt32($bytes,0x3c)
if ($pe -lt 0 -or $pe -gt ($bytes.Length-26) -or [BitConverter]::ToUInt32($bytes,$pe) -ne 0x4550) { throw 'Invalid PE header' }
$machine=[BitConverter]::ToUInt16($bytes,$pe+4)
$magic=[BitConverter]::ToUInt16($bytes,$pe+24)
$expectedMachine=if($Architecture -eq 'x64'){0x8664}else{0x14c}
$expectedMagic=if($Architecture -eq 'x64'){0x20b}else{0x10b}
if($machine -ne $expectedMachine -or $magic -ne $expectedMagic){throw 'Wrong PE architecture'}
if(([BitConverter]::ToUInt16($bytes,$pe+22) -band 0x2000) -eq 0){throw 'PE is not a DLL'}
$raw=@(& dumpbin.exe /nologo /exports $dll.FullName 2>&1)
if($LASTEXITCODE -ne 0){throw 'dumpbin exports failed'}
New-Item -ItemType Directory -Force $ReportDirectory|Out-Null
$raw|Set-Content -Encoding utf8 (Join-Path $ReportDirectory 'EXPORTS.txt')
$names=@([regex]::Matches(($raw -join [Environment]::NewLine),'(?m)^\s+\d+\s+[0-9A-Fa-f]+\s+[0-9A-Fa-f]{8}\s+(\S+)')|ForEach-Object{$_.Groups[1].Value})
# The x86 build also exports its stdcall decorated name; the public undecorated
# name is mandatory for both architectures. Reject accidental test-hook exports.
$allowed=if($Architecture -eq 'x86'){@('GameInputCreate','_GameInputCreate@4')}else{@('GameInputCreate')}
$rawText=$raw -join [Environment]::NewLine
$counts=[regex]::Matches($rawText,'(?m)^\s+(\d+) number of (?:functions|names)\s*
if($names.Count -ne $allowed.Count -or @($allowed|Where-Object{$_ -cnotin $names}).Count -ne 0 -or @($names|Where-Object{$_ -cnotin $allowed}).Count -ne 0){throw "Unexpected exports: $($names -join ', ')"}
$header=(git hash-object gameinput.h).Trim()
if($LASTEXITCODE -ne 0 -or $header -ne '61df6a8df861a151b71cfe77463240c98b38e155'){throw 'Legacy GameInput ABI header differs from stable 1.1.0; review required'}
@("Architecture: $Architecture","Machine: $machine","Exports: $($names -join ', ')","ABI header SHA: $header",'Result: PASS')|Set-Content -Encoding ascii (Join-Path $ReportDirectory 'ABI.txt')
Get-Content (Join-Path $ReportDirectory 'ABI.txt')
)
if($counts.Count -ne 2 -or @($counts|Where-Object{[int]$_.Groups[1].Value -ne $names.Count}).Count -ne 0){throw 'Export count mismatch (anonymous export or unreadable table)'}
if('GameInputCreate' -cnotin $names -or @($names|Where-Object{$_ -cnotin $allowed}).Count -ne 0){throw "Unexpected exports: $($names -join ', ')"}
$header=(git hash-object gameinput.h).Trim()
if($LASTEXITCODE -ne 0 -or $header -ne '61df6a8df861a151b71cfe77463240c98b38e155'){throw 'Legacy GameInput ABI header differs from stable 1.1.0; review required'}
@("Architecture: $Architecture","Machine: $machine","Exports: $($names -join ', ')","ABI header SHA: $header",'Result: PASS')|Set-Content -Encoding ascii (Join-Path $ReportDirectory 'ABI.txt')
Get-Content (Join-Path $ReportDirectory 'ABI.txt')
