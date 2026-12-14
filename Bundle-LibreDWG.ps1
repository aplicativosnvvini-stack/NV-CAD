param([Parameter(Mandatory=$true)][string]$Package,[switch]$ImportOnly)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$Package = (Resolve-Path $Package).Path
$base = 'https://github.com/LibreDWG/libredwg/releases/download/0.14'
$work = Join-Path $env:RUNNER_TEMP 'nv-libredwg'
New-Item -ItemType Directory -Force $work | Out-Null
function Get-Verified([string]$Name,[string]$Hash) {
  $path = Join-Path $work $Name
  Invoke-WebRequest -Uri "$base/$Name" -OutFile $path
  if ((Get-FileHash $path -Algorithm SHA256).Hash -ne $Hash) { throw "SHA256 mismatch: $Name" }
  return $path
}
$binary = Get-Verified 'libredwg-0.14-win64.zip' '1AD7E15344D20B3426C3435B078D82FB84B35062815946B2CCA9C5FC9810FEA8'
$source = Get-Verified 'libredwg-0.14.tar.gz' 'CB6EE0B078C6D9E0F09D66F1FEAC33BA6342DF88AE544E9F9335FAB475218351'
$target = Join-Path $Package 'LibreDWG'
Expand-Archive -Path $binary -DestinationPath $target -Force
$srcdir = Join-Path $target 'Corresponding-source'
New-Item -ItemType Directory -Force $srcdir | Out-Null
Copy-Item $source $srcdir
# Include upstream source, copyright and licensing documentation alongside the unmodified binary.
$entries = @(tar -tf $source)
if ($LASTEXITCODE -ne 0) { throw 'Unable to list upstream source' }
$docs = @($entries | Where-Object { $_ -match '^[^/]+/(COPYING|COPYING\.LIB|LICENSE|README|AUTHORS)$' })
if (-not ($docs | Where-Object { $_ -match '/COPYING$' })) { throw 'Upstream GPL license not found' }
foreach ($doc in $docs) {
  $leaf = Split-Path $doc -Leaf
  tar -xf $source -C $work $doc
  if ($LASTEXITCODE -ne 0) { throw "Unable to extract $doc" }
  Copy-Item (Join-Path $work $doc) (Join-Path $srcdir $leaf)
}
$exe = Get-ChildItem $target -Recurse -File -Filter dwg2dxf.exe | Select-Object -First 1
if (-not $exe) { throw 'dwg2dxf.exe missing from bundled archive' }
& $exe.FullName --version
if ($LASTEXITCODE -ne 0) { throw 'Bundled converter failed startup' }
$fixture = $entries | Where-Object { $_ -match '/test/test-data/2004/Line\.dwg$' } | Select-Object -First 1
if ($fixture) {
  tar -xf $source -C $work $fixture
  if ($LASTEXITCODE -ne 0) { throw 'Cannot extract DWG test fixture' }
  $testPath = Join-Path $work $fixture
} else {
  $testPath = Join-Path $work 'Line.dwg'
  Invoke-WebRequest -Uri 'https://raw.githubusercontent.com/LibreDWG/libredwg/0.14/test/test-data/2004/Line.dwg' -OutFile $testPath
}
$env:QT_QPA_PLATFORM = 'offscreen'
$p = Start-Process -FilePath (Join-Path $Package 'NVCAD.exe') -ArgumentList @('--test-dwg', ('"' + $testPath + '"')) -Wait -PassThru -NoNewWindow
if ($p.ExitCode -ne 0) { throw "NV-CAD bundled DWG integration failed (exit $($p.ExitCode))" }
Write-Host 'Bundled DWG converter and real DWG import smoke test passed.'

if ($ImportOnly) { return }
$writer = Get-ChildItem $target -Recurse -File -Filter dxf2dwg.exe | Select-Object -First 1
if (-not $writer) { throw 'dxf2dwg.exe missing from bundled archive' }
$p = Start-Process -FilePath (Join-Path $Package 'NVCAD.exe') -ArgumentList '--test-dwg-save' -Wait -PassThru -NoNewWindow
if ($p.ExitCode -ne 0) { if (Test-Path dwg-save-error.txt) { Get-Content dwg-save-error.txt }; throw "NV-CAD DWG save and geometry round-trip failed (exit $($p.ExitCode))" }
Write-Host 'DWG save and geometry round-trip passed.'
