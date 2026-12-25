param([switch]$OnlyTests,[switch]$UpgradeTests,[switch]$SelectionTests,[switch]$Package)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio with Desktop C++ and a Windows SDK is required' }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
New-Item -ItemType Directory -Force bin | Out-Null
function Build-Program($src,$name,$subsystem,$res="bin\app.res",$elevation="asInvoker") {
    $manifest = "/MANIFESTUAC:level='$elevation' uiAccess='false'"
    & cl.exe /nologo /O2 /MT /EHsc /std:c++20 /utf-8 /W3 /permissive- /guard:cf /DUNICODE /D_UNICODE "/Fobin\$name.obj" "/Febin\$name.exe" $src $res /link /DYNAMICBASE /NXCOMPAT /MANIFEST:EMBED $manifest "/SUBSYSTEM:$subsystem"
    if ($LASTEXITCODE) { throw "Compilation failed for $name" }
}
& rc.exe /nologo /fo bin\app.res assets\desktop.rc
if($LASTEXITCODE){throw 'Application resources failed'}
if (!$OnlyTests){Build-Program src/app.cpp InstallTracker WINDOWS}
if ($Package) {
    $wix=Join-Path ${env:ProgramFiles(x86)} 'WiX Toolset v3.14\bin'
    if($env:WIX){$wix=Join-Path $env:WIX 'bin'}
    if(!(Test-Path "$wix\candle.exe")){$wix=Split-Path (Get-Command candle.exe).Source}
    & "$wix\candle.exe" -nologo -out bin\InstallTracker.wixobj setup\InstallTracker.wxs
    if($LASTEXITCODE){throw 'MSI compiler failed'}
    & "$wix\light.exe" -nologo -out bin\InstallTracker.msi bin\InstallTracker.wixobj
    if($LASTEXITCODE){throw 'MSI link failed'}
    & rc.exe /nologo /d IT_SETUP /fo bin\setup.res assets\desktop.rc
    if($LASTEXITCODE){throw 'Setup resources failed'}
    Build-Program setup/launcher.cpp InstallTrackerSetup WINDOWS bin\setup.res requireAdministrator
}
Build-Program tests/fixture.cpp fixture WINDOWS
Build-Program tests/selection.cpp selection CONSOLE
if($SelectionTests){return}
Build-Program tests/upgrade.cpp upgrade CONSOLE
if($UpgradeTests){return}
$testNames='model','desktop','screen','privilege','relocate','windows','capture'
$testSources=$testNames | ForEach-Object {"tests/$_.cpp"}
& cl.exe /nologo /c /MP3 /O2 /MT /EHsc /std:c++20 /utf-8 /W3 /permissive- /guard:cf /DUNICODE /D_UNICODE /Fobin/ $testSources
if($LASTEXITCODE){throw 'Tests failed to compile'}
foreach($name in $testNames){
    & link.exe /nologo /DYNAMICBASE /NXCOMPAT /guard:cf /MANIFEST:EMBED /SUBSYSTEM:CONSOLE "/out:bin\$name.exe" "bin\$name.obj" bin\app.res
    if($LASTEXITCODE){throw "Test link failed for $name"}
}
& cl.exe /nologo /O2 /MT /EHsc /std:c++20 /utf-8 /W3 /permissive- /guard:cf /DUNICODE /D_UNICODE /DIT_COMPARE_REGISTRY /Fobin\compare.obj /Febin\compare.exe tests/windows.cpp /link /SUBSYSTEM:CONSOLE
if ($LASTEXITCODE) { throw 'Compilation failed for comparison' }
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x86 -host_arch=x64'
Build-Program tests/fixture.cpp fixture32 WINDOWS
$bytes=[IO.File]::ReadAllBytes((Resolve-Path bin/fixture32.exe))
if ([BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes,60)+4) -ne 332) { throw 'Expected x86 fixture' }
