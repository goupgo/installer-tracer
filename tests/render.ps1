$ErrorActionPreference='Stop'
./bin/screen.exe
if($LASTEXITCODE){throw "Screen test returned $LASTEXITCODE"}
Add-Type -AssemblyName System.Drawing
foreach($n in 'home','tools','session'){
  $bmp=[System.Drawing.Image]::FromFile((Resolve-Path "bin/$n.bmp").Path)
  try{$bmp.Save((Join-Path $PWD "bin/$n.png"),[System.Drawing.Imaging.ImageFormat]::Png)}
  finally{$bmp.Dispose()}
}
