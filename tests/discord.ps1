# This opt-in branch job uses only the official public Windows package.
# Read the independent Microsoft WinGet record. No installer or capture is uploaded.
$ErrorActionPreference = 'Stop'
$manifestUrl = 'https://raw.githubusercontent.com/microsoft/winget-pkgs/master/manifests/d/Discord/Discord/1.0.9275/Discord.Discord.installer.yaml'
$package = 'https://stable.dl2.discordapp.net/distro/app/stable/win/x64/1.0.9275/DiscordSetup.exe'
$manifest = (Invoke-WebRequest -Uri $manifestUrl -TimeoutSec 30).Content
if ($manifest -is [byte[]]) { $manifest = [Text.Encoding]::UTF8.GetString($manifest) }
if (!$manifest.Contains($package)) { throw 'Unexpected package URL' }
$expected = [regex]::Match($manifest,'(?im)^\s*InstallerSha256:\s*([A-F0-9]{64})\s*$').Groups[1].Value
if ($expected.Length -ne 64) { throw 'Manifest lacks a digest' }
$dir = Join-Path $env:RUNNER_TEMP 'Kiểm tra bộ cài (x64)'
New-Item -ItemType Directory -Path $dir | Out-Null
$path = Join-Path $dir 'DiscordSetup.exe'
& curl.exe --fail --silent --show-error --max-time 120 --proto '=https' --location --max-redirs 3 --output $path $package
if ($LASTEXITCODE) { throw 'Official download failed' }
$actual = (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
if ($actual -ne $expected) { throw 'Public download differs from Microsoft catalog' }
$sig = Get-AuthenticodeSignature -LiteralPath $path
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.GetNameInfo('SimpleName',$false) -ne 'Discord Inc.') { throw "Unexpected signature status $($sig.Status)" }
Write-Host "DISCORD public WinGet digest $actual verified, publisher Discord Inc."
& ./bin/selection.exe --select $path
if ($LASTEXITCODE) { throw "Discord selection result $LASTEXITCODE" }
& ./bin/selection.exe --observe $path
if ($LASTEXITCODE) { throw "Discord installation result $LASTEXITCODE" }
