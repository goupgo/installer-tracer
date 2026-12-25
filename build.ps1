param([switch]$UpgradeTests,[switch]$OnlyTests,[switch]$SelectionTests)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio with Desktop C++ and a Windows SDK is required' }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
New-Item -ItemType Directory -Force bin | Out-Null
function Build-Program($src,$name,$subsystem) {
    & cl.exe /nologo /O2 /MT /EHsc /std:c++20 /utf-8 /W3 /permissive- /guard:cf /DUNICODE /D_UNICODE "/Fobin\$name.obj" "/Febin\$name.exe" $src /link /DYNAMICBASE /NXCOMPAT "/SUBSYSTEM:$subsystem"
    if ($LASTEXITCODE) { throw "Compilation failed for $name" }
}
if ($UpgradeTests) {
    Build-Program src/app.cpp InstallTracker WINDOWS
    Build-Program tests/upgrade.cpp upgrade CONSOLE
    Build-Program tests/fixture.cpp fixture WINDOWS
    Build-Program tests/selection.cpp selection CONSOLE
    return
}
if ($SelectionTests) {
    Build-Program src/app.cpp InstallTracker WINDOWS
    Build-Program tests/fixture.cpp fixture WINDOWS
    Build-Program tests/selection.cpp selection CONSOLE
    return
}
Build-Program tests/fixture.cpp fixture WINDOWS
Build-Program tests/windows.cpp windows CONSOLE
Build-Program tests/model.cpp model CONSOLE
Build-Program tests/desktop.cpp desktop CONSOLE
& cl.exe /nologo /O2 /MT /EHsc /std:c++20 /utf-8 /W3 /permissive- /guard:cf /DUNICODE /D_UNICODE /DIT_COMPARE_REGISTRY /Fobin\compare.obj /Febin\compare.exe tests/windows.cpp /link /SUBSYSTEM:CONSOLE
if ($LASTEXITCODE) { throw 'Compilation failed for comparison' }
if (!$OnlyTests) { Build-Program src/app.cpp InstallTracker WINDOWS }
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x86 -host_arch=x64'
Build-Program tests/fixture.cpp fixture32 WINDOWS
$bytes=[IO.File]::ReadAllBytes((Resolve-Path bin/fixture32.exe))
if ([BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes,60)+4) -ne 332) { throw 'Expected x86 fixture' }
