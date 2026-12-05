param(
  [string]$CacheRoot = (Join-Path $env:LOCALAPPDATA 'DragonC5169'),
  [string]$SeedTools = (Join-Path $env:USERPROFILE '.platformio\tools'),
  [ValidateRange(1,16)][int]$Jobs = 6,
  [switch]$Package
)
$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$CacheRoot = [IO.Path]::GetFullPath($CacheRoot)
$python = Join-Path $CacheRoot 'venv\Scripts\python.exe'
$core = Join-Path $CacheRoot 'platformio'
$toolRoot = Join-Path $core 'tools'
New-Item -ItemType Directory -Force -Path $toolRoot | Out-Null
foreach ($tool in @('toolchain-riscv32-esp','tool-esptoolpy')) {
  $destination = Join-Path $toolRoot $tool
  if (-not (Test-Path -LiteralPath $destination)) {
    Copy-Item -LiteralPath (Join-Path $SeedTools $tool) -Destination $destination -Recurse
  }
  $manifest = Get-Content -LiteralPath (Join-Path $destination 'package.json') -Raw | ConvertFrom-Json
  $expected = if ($tool -eq 'toolchain-riscv32-esp') { '14.2.0+20260121' } else { '5.4.0' }
  if ($manifest.version -ne $expected) { throw "Unexpected $tool version; expected $expected" }
}
if (-not (Test-Path -LiteralPath $python)) {
  & (Join-Path $env:USERPROFILE '.platformio\penv\Scripts\python.exe') -m venv (Join-Path $CacheRoot 'venv')
  if ($LASTEXITCODE -ne 0) { throw 'Python environment creation failed' }
  & $python -m pip install 'platformio==6.2.0' 'esptool==5.4.0'
  if ($LASTEXITCODE -ne 0) { throw 'Build tool installation failed' }
}
$names = @('PLATFORMIO_CORE_DIR','PLATFORMIO_PACKAGES_DIR','PLATFORMIO_PLATFORMS_DIR','PLATFORMIO_CACHE_DIR','PLATFORMIO_GLOBALLIB_DIR','DRAGON_C5_TOOLCHAIN_DIR','IDF_TOOLS_PATH','PYTHONUTF8','PYTHONIOENCODING','PATH')
$previous = @{}
foreach ($name in $names) { $previous[$name] = [Environment]::GetEnvironmentVariable($name,'Process') }
try {
  $env:PLATFORMIO_CORE_DIR = $core
  $env:PLATFORMIO_PACKAGES_DIR = Join-Path $core 'packages'
  $env:PLATFORMIO_PLATFORMS_DIR = Join-Path $core 'platforms'
  $env:PLATFORMIO_CACHE_DIR = Join-Path $core '.cache'
  $env:PLATFORMIO_GLOBALLIB_DIR = Join-Path $core 'lib'
  $env:DRAGON_C5_TOOLCHAIN_DIR = Join-Path $toolRoot 'toolchain-riscv32-esp'
  $env:IDF_TOOLS_PATH = $core
  $env:PYTHONUTF8 = '1'; $env:PYTHONIOENCODING = 'utf-8'
  $env:PATH = "$(Join-Path $env:DRAGON_C5_TOOLCHAIN_DIR 'bin');$(Split-Path $python -Parent);$env:PATH"
  Push-Location $projectRoot
  try {
    & $python -m platformio run -e waveshare_c5_169 -j $Jobs
    if ($LASTEXITCODE -ne 0) { throw 'C5 build failed' }
    if ($Package) {
      & $python tools/build_release.py --board waveshare_c5_169 --skip-build
      if ($LASTEXITCODE -ne 0) { throw 'C5 package failed' }
    }
    if (-not $Package) {
      # The C5 platform's buildfs target clears the application build directory.
      $mkfs = Join-Path $env:USERPROFILE '.platformio/packages/tool-mklittlefs/mklittlefs.exe'
      & $mkfs -c firmware/data -b 4096 -p 256 -s 4128768 .pio/build/waveshare_c5_169/littlefs.bin
      if ($LASTEXITCODE -ne 0) { throw 'C5 filesystem image failed' }
    }
  } finally { Pop-Location }
} finally {
  foreach ($name in $names) { [Environment]::SetEnvironmentVariable($name,$previous[$name],'Process') }
}
