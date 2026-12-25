$ErrorActionPreference='Stop'
$path = Join-Path $env:ProgramFiles "InstallTracker\InstallTracker.exe"
$setup = (Resolve-Path 'bin/InstallTrackerSetup.exe').Path
if ($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or (Test-Path (Split-Path $path))) {
    throw 'Only a clean disposable hosted runner may run setup automatically'
}
foreach($pair in @(@('bin/InstallTracker.exe','asInvoker'),@($setup,'requireAdministrator'))){
    if(![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Resolve-Path $pair[0]).Path)).Contains($pair[1])){throw 'Missing requestedExecutionLevel'}
}
$code=(Start-Process -FilePath $setup -ArgumentList '/quiet' -Wait -PassThru).ExitCode
if ($code) {throw "Setup returned $code"}
try{
    if((Get-FileHash $path).Hash -ne (Get-FileHash bin/InstallTracker.exe).Hash) {throw 'Unexpected MSI file'}
    $shortcut=Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'InstallTracker.lnk'
    if(!(Test-Path $shortcut)){throw 'Shortcut missing'}
    Write-Host 'SETUP verified installed desktop hash, shortcut and manifests'
}finally{
    $uninstall=(Start-Process -FilePath "$env:SystemRoot\System32\msiexec.exe" -ArgumentList '/x {A5B02E2D-13AD-4E96-B4EF-4A3140CF529B} /qn /norestart' -Wait -PassThru).ExitCode
    if($uninstall -or (Test-Path $path) -or (Test-Path $shortcut)){throw "Uninstall failed $uninstall"}
    Write-Host 'SETUP verified uninstall'
}
