param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release'
)
$ErrorActionPreference='Stop'
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$msbuild=& $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild/**/Bin/MSBuild.exe' | Select-Object -First 1
if(!$msbuild){throw 'Install Visual Studio 2022 with Desktop development with C++ and Windows SDK.'}
& $msbuild (Join-Path $PSScriptRoot 'PetitPlanetGM.sln') /m /nologo /v:minimal "/p:Configuration=$Configuration" /p:Platform=x64
if($LASTEXITCODE -ne 0){throw 'Build failed'}
Copy-Item (Join-Path $PSScriptRoot 'tests/api-table-code.bin') (Join-Path $PSScriptRoot 'bin/api-table-code.bin') -Force
Copy-Item (Join-Path $PSScriptRoot 'tests/fishing-fixtures') (Join-Path $PSScriptRoot 'bin') -Recurse -Force
Push-Location (Join-Path $PSScriptRoot 'bin')
try { & ./GMTests.exe; if($LASTEXITCODE -ne 0){throw 'Contract tests failed'} } finally { Pop-Location }
