$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed: $LASTEXITCODE" }
}
Invoke-Checked cmake @('-S','.','-B','build-x64','-G','Visual Studio 17 2022','-A','x64')
Invoke-Checked cmake @('--build','build-x64','--config','Release','--parallel')
Invoke-Checked ctest @('--test-dir','build-x64','-C','Release','--output-on-failure','--timeout','60')
Invoke-Checked cmake @('-S','.','-B','build-x86','-G','Visual Studio 17 2022','-A','Win32')
Invoke-Checked cmake @('--build','build-x86','--config','Release','--target','tip_tests','--parallel')
Invoke-Checked ctest @('--test-dir','build-x86','-C','Release','-R','tip_lifetime_privacy','--output-on-failure')
$nsis = Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'
if (!(Test-Path $nsis)) { throw 'Install NSIS first.' }
New-Item -ItemType Directory -Force dist | Out-Null
$package = Join-Path $PWD 'dist\Lingua-Setup-x64.exe'
Invoke-Checked $nsis @("/DBIN64=$PWD\build-x64\Release","/DBIN32=$PWD\build-x86\Release","/DPACKAGE=$package",'installer\Lingua.nsi')
if (!(Test-Path $package)) { throw 'Installer missing' }
Write-Host "Built: $package"

