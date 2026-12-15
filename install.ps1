# BelhavenBlade native Windows installer. Accepts the same --long-options as install.sh.
Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Prefix = Join-Path $env:LOCALAPPDATA "Programs\BelhavenBlade"
$DataDir = if ($env:BELHAVENBLADE_DATA_DIR) { $env:BELHAVENBLADE_DATA_DIR } else { Join-Path $env:LOCALAPPDATA "BelhavenBlade" }
$TargetHost = "none"
$Transport = "stdio"
$Runtime = "auto"
$Scope = ""
$DryRun = $false
$Yes = $false
$Offline = $false
$Uninstall = $false
$Purge = $false
$KaliAll = $false

function Show-Usage {
  @"
BelhavenBlade Windows installer
  --dry-run --yes --prefix PATH --scope PATH
  --host none|ollama|opencode|lmstudio|omp|all
  --transport stdio|http --runtime auto|native|wsl|container
  --offline --repair --uninstall --purge

Linux-only Kali packages are supported through a separately configured Kali
WSL2 environment, not by modifying Windows or a non-Kali Linux repository.
"@
}

for ($i = 0; $i -lt $args.Count; $i++) {
  $arg = $args[$i]
  switch ($arg) {
    "--dry-run" { $DryRun = $true }
    "--yes" { $Yes = $true }
    "--offline" { $Offline = $true }
    "--repair" { }
    "--uninstall" { $Uninstall = $true }
    "--purge" { $Purge = $true }
    "--with-kali-everything" { $KaliAll = $true }
    "--help" { Show-Usage; exit 0 }
    { $_ -in @("--prefix", "--host", "--transport", "--runtime", "--scope") } {
      if ($i + 1 -ge $args.Count) { throw "Missing value after $arg" }
      $value = $args[++$i]
      switch ($arg) {
        "--prefix" { $Prefix = $value }
        "--host" { $TargetHost = $value }
        "--transport" { $Transport = $value }
        "--runtime" { $Runtime = $value }
        "--scope" { $Scope = $value }
      }
    }
    default { throw "Unknown option: $arg" }
  }
}
if ($TargetHost -notin @("none", "ollama", "opencode", "lmstudio", "omp", "all")) { throw "Invalid --host" }
if ($Transport -notin @("stdio", "http")) { throw "Invalid --transport" }
if ($Runtime -notin @("auto", "native", "wsl", "container")) { throw "Invalid --runtime" }
if ($Purge -and -not $Uninstall) { throw "--purge requires --uninstall" }
if ($KaliAll) { throw "Use a Kali WSL2 environment for kali-linux-everything; native Windows installation is not supported." }

if ($DryRun) {
  [pscustomobject]@{ Platform = "windows"; Architecture = $env:PROCESSOR_ARCHITECTURE; PowerShell = $PSVersionTable.PSVersion.ToString();
    Prefix = $Prefix; Data = $DataDir; Host = $TargetHost; Transport = $Transport; Runtime = $Runtime;
    Uninstall = $Uninstall; Purge = $Purge; ChangesMade = $false } | Format-List
  exit 0
}

$Binary = Join-Path $Prefix "bin\belhavenblade.exe"
$Shared = Join-Path $Prefix "share\belhavenblade"
$Adapters = Join-Path $Shared "adapters"

function Confirm-Action([string]$Message) {
  if ($Yes) { return }
  $answer = Read-Host "$Message [y/N]"
  if ($answer -notmatch '^(y|yes)$') { throw "Cancelled." }
}

function Remove-HostEntries {
  if ($TargetHost -in @("none", "all")) { $hosts = @("ollama", "opencode", "lmstudio", "omp") } else { $hosts = @($TargetHost) }
  if (Test-Path $Binary) {
    foreach ($item in $hosts) {
      & $Binary integrate --host $item --remove --adapters $Adapters --data-dir $DataDir
    }
  }
}

if ($Uninstall) {
  Remove-HostEntries
  $manifest = Join-Path $Shared "install-manifest.txt"
  $prefixFull = [IO.Path]::GetFullPath($Prefix).TrimEnd('\') + '\'
  if (Test-Path $manifest) {
    Get-Content $manifest | ForEach-Object {
      $candidate = [IO.Path]::GetFullPath($_)
      if ($candidate.StartsWith($prefixFull, [StringComparison]::OrdinalIgnoreCase)) { Remove-Item -LiteralPath $candidate -Force -ErrorAction SilentlyContinue }
    }
    Remove-Item -LiteralPath $manifest -Force -ErrorAction SilentlyContinue
  } else {
    Remove-Item -LiteralPath $Binary -Force -ErrorAction SilentlyContinue
  }
  $userPath = [Environment]::GetEnvironmentVariable("Path", "User")
  if ($userPath) {
    $binPath = Join-Path $Prefix "bin"
    $updated = (($userPath -split ';') | Where-Object { $_ -and $_ -ne $binPath }) -join ';'
    [Environment]::SetEnvironmentVariable("Path", $updated, "User")
  }
  if ($Purge) {
    $dataFull = [IO.Path]::GetFullPath($DataDir)
    if ($dataFull -eq [IO.Path]::GetFullPath($HOME) -or $dataFull -eq [IO.Path]::GetPathRoot($dataFull)) { throw "Unsafe purge path." }
    Confirm-Action "Permanently delete evidence and state at $dataFull?"
    if (Test-Path -LiteralPath $dataFull) { Remove-Item -LiteralPath $dataFull -Recurse -Force }
  }
  Write-Host "BelhavenBlade was uninstalled. Timestamped host backups were preserved."
  exit 0
}

function Find-CMake { return Get-Command cmake -ErrorAction SilentlyContinue }
function Find-Compiler {
  $compilerCommands = Get-Command -Name @("cl", "clang++", "g++", "clang-cl") -ErrorAction SilentlyContinue
  if ($null -ne $compilerCommands) { return $true }
  $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
  if ((Test-Path $vswhere) -and (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)) { return $true }
  return $false
}

if ((-not (Find-CMake) -or -not (Find-Compiler)) -and $Offline) { throw "Build dependencies are missing and --offline was requested." }
if (-not (Find-CMake) -or -not (Find-Compiler)) {
  if (-not $Yes) { throw "Install CMake and Visual Studio C++ Build Tools, or rerun with --yes for winget-assisted installation." }
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { throw "winget is unavailable. Install CMake and C++ Build Tools manually." }
  if (-not (Find-CMake)) { winget install --id Kitware.CMake --exact --silent --accept-source-agreements --accept-package-agreements }
  if (-not (Find-Compiler)) {
    winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --silent --accept-source-agreements --accept-package-agreements `
      --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
  }
  throw "Dependency installation finished. Open a new PowerShell window so PATH and Visual Studio environment changes take effect, then rerun install.ps1."
}

$BuildDir = Join-Path $env:TEMP "belhavenblade-build-$env:USERNAME"
if (Test-Path $BuildDir) { Remove-Item -LiteralPath $BuildDir -Recurse -Force }
New-Item -ItemType Directory -Path $BuildDir -Force | Out-Null
Write-Host "[BelhavenBlade] Building from $Root"
& cmake -S $Root -B $BuildDir -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$Prefix -DBELHAVENBLADE_BUILD_TESTS=OFF
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }
& cmake --build $BuildDir --config Release --parallel
if ($LASTEXITCODE -ne 0) { throw "Build failed." }
& cmake --install $BuildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "Install failed." }
Copy-Item (Join-Path $BuildDir "install_manifest.txt") (Join-Path $Shared "install-manifest.txt") -Force
if (-not (Test-Path $Binary)) { throw "Expected binary not found: $Binary" }

if ($TargetHost -ne "none") {
  if ($TargetHost -eq "all") { $hosts = @("ollama", "opencode", "lmstudio", "omp") } else { $hosts = @($TargetHost) }
  foreach ($item in $hosts) {
    $integration = @("integrate", "--host", $item, "--transport", $Transport, "--adapters", $Adapters, "--data-dir", $DataDir)
    if ($Scope) { $integration += @("--scope", $Scope) }
    & $Binary @integration
    if ($LASTEXITCODE -ne 0) { throw "Host integration failed: $item" }
  }
}

$BinDirectory = Join-Path $Prefix "bin"
$userPath = [Environment]::GetEnvironmentVariable("Path", "User")
$parts = if ($userPath) { @($userPath -split ';') } else { @() }
if ($parts -notcontains $BinDirectory) {
  [Environment]::SetEnvironmentVariable("Path", (($parts + $BinDirectory) -join ';'), "User")
}
$doctor = @("doctor", "--adapters", $Adapters, "--data-dir", $DataDir)
if ($Scope) { $doctor += @("--scope", $Scope) }
& $Binary @doctor
Write-Host "[BelhavenBlade] Installed $Binary. Open a new terminal to use the updated PATH."
