# Builds Quaker3D_Unreal-Setup.zip: runs Inno Setup to make the setup exe from the packaged Windows build, then zips it.
param([string]$Build = 'F:\source\repos\Quaker3D_Unreal_Build\Windows', [string]$Out = (Join-Path $env:TEMP 'q3dU_zip\Quaker3D_Unreal-Setup.zip'))
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Inno Setup 6 (ISCC.exe) not found.' }
$env:Q3U_BUILD = $Build
$exeDir = Join-Path $env:TEMP 'q3dU_iss'
Remove-Item (Join-Path $exeDir 'Quaker3D_Unreal-Setup.exe') -ErrorAction SilentlyContinue
& $iscc /Q (Join-Path $PSScriptRoot 'Quaker3D_Unreal.iss')
if ($LASTEXITCODE -ne 0) { throw "ISCC failed ($LASTEXITCODE)" }
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null
if (Test-Path $Out) { Remove-Item $Out }
Compress-Archive -Path (Join-Path $exeDir 'Quaker3D_Unreal-Setup.exe') -DestinationPath $Out
Write-Host "Wrote $Out"
