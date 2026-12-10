$ErrorActionPreference = 'Stop'
# Download the standalone converter directly from its upstream publisher.
$target = Join-Path $PSScriptRoot 'LibreDWG'
$zip = Join-Path $env:TEMP 'libredwg-0.14-win64.zip'
Invoke-WebRequest -Uri 'https://github.com/LibreDWG/libredwg/releases/download/0.14/libredwg-0.14-win64.zip' -OutFile $zip
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash
if ($hash -ne '1AD7E15344D20B3426C3435B078D82FB84B35062815946B2CCA9C5FC9810FEA8') { throw 'Unexpected LibreDWG archive hash; download from the official release page manually.' }
Expand-Archive -Path $zip -DestinationPath $target -Force
$exe = Get-ChildItem $target -Recurse -Filter dwg2dxf.exe | Select-Object -First 1
if (-not $exe) { throw 'dwg2dxf.exe missing from archive' }
& $exe.FullName --version
Write-Host 'LibreDWG installed alongside NV-CAD. Restart the application if needed.'
