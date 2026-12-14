param(
    [ValidateSet('Debug','Release')][string]$Configuration='Release',
    [string]$VMProtectSdkRoot
)
$ErrorActionPreference='Stop'
$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$msbuild=& $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild/**/Bin/MSBuild.exe' | Select-Object -First 1
if(!$msbuild){throw 'Install Visual Studio 2022 with Desktop development with C++ and Windows SDK.'}
if ($VMProtectSdkRoot) {
    $sdk = Get-Item -LiteralPath $VMProtectSdkRoot
    if (!$sdk.PSIsContainer) { throw 'VMProtectSdkRoot must be an SDK directory.' }
    $header = Join-Path $sdk.FullName 'Include/C/VMProtectSDK.h'
    $library = Join-Path $sdk.FullName 'Lib/Windows/VMProtectSDK64.lib'
    if (!(Test-Path -LiteralPath $header -PathType Leaf) -or !(Test-Path -LiteralPath $library -PathType Leaf)) {
        $header = Join-Path $sdk.FullName 'VMProtectSDK.h'
        $library = Join-Path $sdk.FullName 'VMProtectSDK64.lib'
    }
    if (!(Test-Path -LiteralPath $header -PathType Leaf) -or !(Test-Path -LiteralPath $library -PathType Leaf)) {
        throw 'Select the VMProtect installation directory or a folder containing VMProtectSDK.h and VMProtectSDK64.lib.'
    }
    if (!(Select-String -LiteralPath $header -Pattern 'VMProtectFunctionVirtualization' -SimpleMatch -Quiet)) {
        throw 'Whole-function markers require the VMProtect 3.10.6 or newer SDK.'
    }
    $includeDir = Split-Path -Parent $header
    $project = Join-Path $PSScriptRoot 'PetitPlanetGM.vcxproj'
    & $msbuild $project /m /nologo /v:minimal "/p:Configuration=$Configuration" /p:Platform=x64 `
        "/p:VMProtectSdkIncludeDir=$includeDir" "/p:VMProtectSdkLibrary=$library"
    if ($LASTEXITCODE -ne 0) { throw 'Build with VMProtect markers failed.' }
    return
}
& $msbuild (Join-Path $PSScriptRoot 'PetitPlanetGM.sln') /m /nologo /v:minimal "/p:Configuration=$Configuration" /p:Platform=x64
if($LASTEXITCODE -ne 0){throw 'Build failed'}
Copy-Item (Join-Path $PSScriptRoot 'tests/api-table-code.bin') (Join-Path $PSScriptRoot 'bin/api-table-code.bin') -Force
Copy-Item (Join-Path $PSScriptRoot 'tests/fishing-fixtures') (Join-Path $PSScriptRoot 'bin') -Recurse -Force
Push-Location (Join-Path $PSScriptRoot 'bin')
try { & ./GMTests.exe; if($LASTEXITCODE -ne 0){throw 'Contract tests failed'} } finally { Pop-Location }
