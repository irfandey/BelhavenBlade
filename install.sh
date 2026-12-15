#!/usr/bin/env bash
# BelhavenBlade cross-platform installer. Run with: bash install.sh --help
set -Eeuo pipefail
IFS=$'\n\t'

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${HOME:-$USERPROFILE}/.local"
DATA_DIR="${BELHAVENBLADE_DATA_DIR:-${XDG_STATE_HOME:-${HOME:-$USERPROFILE}/.local/state}/belhavenblade}"
HOST="none"
TRANSPORT="stdio"
RUNTIME="auto"
SCOPE=""
DRY=0
YES=0
OFFLINE=0
UNINSTALL=0
PURGE=0
KALI_ALL=0

fail() { printf 'BelhavenBlade installer: %s\n' "$*" >&2; exit 2; }
log() { printf '[BelhavenBlade] %s\n' "$*"; }
usage() { cat <<'EOF'
BelhavenBlade installer

bash install.sh [options]
  --dry-run                 Show the plan without changing the system
  --yes                     Accept dependency installation and confirmations
  --prefix PATH             Default: ~/.local
  --host none|ollama|opencode|lmstudio|omp|all
  --transport stdio|http    Default: stdio
  --runtime auto|native|wsl|container
  --scope PATH              Optional confirmed scope embedded in host entries
  --with-kali-everything    Install kali-linux-everything on Kali only
  --offline                 Never install packages or access the network
  --repair                  Rebuild and reinstall (default behavior)
  --uninstall               Remove installed files and managed host entries
  --purge                   With --uninstall, also remove local evidence/state
  --help                    Show this help

On Git Bash/MSYS2, this script delegates to install.ps1. On native Windows,
run install.cmd or powershell -File install.ps1 with the same options.
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dry-run) DRY=1 ;;
    --yes|-y) YES=1 ;;
    --prefix|--host|--transport|--runtime|--scope)
      [[ $# -ge 2 ]] || fail "Missing value after $1"
      case "$1" in
        --prefix) PREFIX="$2" ;; --host) HOST="$2" ;; --transport) TRANSPORT="$2" ;;
        --runtime) RUNTIME="$2" ;; --scope) SCOPE="$2" ;;
      esac
      shift ;;
    --with-kali-everything) KALI_ALL=1 ;;
    --offline) OFFLINE=1 ;;
    --repair) ;;
    --uninstall) UNINSTALL=1 ;;
    --purge) PURGE=1 ;;
    --help|-h) usage; exit 0 ;;
    *) fail "Unknown option: $1" ;;
  esac
  shift
done

[[ -n "$PREFIX" ]] || fail "--prefix must not be empty"
case "$HOST" in none|ollama|opencode|lmstudio|omp|all) ;; *) fail "Invalid --host: $HOST" ;; esac
case "$TRANSPORT" in stdio|http) ;; *) fail "Invalid --transport: $TRANSPORT" ;; esac
case "$RUNTIME" in auto|native|wsl|container) ;; *) fail "Invalid --runtime: $RUNTIME" ;; esac
[[ "$PURGE" -eq 0 || "$UNINSTALL" -eq 1 ]] || fail "--purge requires --uninstall"
[[ "$OFFLINE" -eq 0 || "$KALI_ALL" -eq 0 ]] || fail "--offline cannot be combined with --with-kali-everything"
[[ "$PREFIX" != *$'\n'* && "$PREFIX" != *$'\r'* ]] || fail "--prefix must not contain line breaks"

# Native Windows Bash environments use the PowerShell implementation so that
# Windows paths, CMake generators, and native binaries are handled correctly.
case "${OSTYPE:-}" in
  msys*|cygwin*|win32*)
    command -v powershell.exe >/dev/null 2>&1 || command -v pwsh.exe >/dev/null 2>&1 || fail "PowerShell is required on Windows."
    PS=(powershell.exe); command -v pwsh.exe >/dev/null 2>&1 && PS=(pwsh.exe)
    SCRIPT="$ROOT/install.ps1"; command -v cygpath >/dev/null 2>&1 && SCRIPT="$(cygpath -w "$SCRIPT")"
    if [[ "$DRY" -eq 1 ]]; then log "Would delegate to install.ps1"; exit 0; fi
    # Preserve the original portable options. Bash has already validated them.
    PS_ARGS=(-NoProfile -ExecutionPolicy Bypass -File "$SCRIPT" --prefix "$PREFIX" --host "$HOST"
      --transport "$TRANSPORT" --runtime "$RUNTIME")
    [[ -n "$SCOPE" ]] && PS_ARGS+=(--scope "$SCOPE")
    [[ "$YES" -eq 1 ]] && PS_ARGS+=(--yes)
    [[ "$OFFLINE" -eq 1 ]] && PS_ARGS+=(--offline)
    [[ "$UNINSTALL" -eq 1 ]] && PS_ARGS+=(--uninstall)
    [[ "$PURGE" -eq 1 ]] && PS_ARGS+=(--purge)
    exec "${PS[@]}" "${PS_ARGS[@]}"
    ;;
esac

[[ "$(uname -s)" == "Linux" ]] || fail "This install.sh supports Linux and Windows Bash environments. Use install.ps1 on native Windows."
[[ -f /etc/os-release ]] || fail "Cannot identify this Linux distribution through /etc/os-release."
# shellcheck disable=SC1091
. /etc/os-release
DISTRO="${ID:-unknown}"
ARCH="$(uname -m)"
LIBC="unknown"
if command -v ldd >/dev/null 2>&1; then
  LIBC_VERSION="$(ldd --version 2>&1 | head -n 1 || true)"
  if grep -qi musl <<<"$LIBC_VERSION"; then LIBC="musl"; elif grep -Eqi 'glibc|gnu libc' <<<"$LIBC_VERSION"; then LIBC="glibc"; fi
fi
WSL=0
[[ -r /proc/sys/kernel/osrelease ]] && grep -qi microsoft /proc/sys/kernel/osrelease && WSL=1 || true

confirm() {
  [[ "$YES" -eq 1 ]] && return 0
  [[ -t 0 ]] || fail "Confirmation required in a non-interactive shell; rerun with --yes if appropriate."
  local answer=""
  read -r -p "$1 [y/N] " answer
  [[ "$answer" =~ ^[Yy]([Ee][Ss])?$ ]]
}

run_privileged() {
  if [[ "$(id -u)" -eq 0 ]]; then "$@"
  elif command -v sudo >/dev/null 2>&1; then sudo "$@"
  else fail "Administrator access is required for: $*"
  fi
}

install_dependencies() {
  [[ "$OFFLINE" -eq 0 ]] || fail "Build dependencies are missing and --offline was requested."
  confirm "Install a C++ compiler, CMake, and Ninja with the native package manager?" || fail "Dependencies are required."
  if command -v apt-get >/dev/null 2>&1; then
    run_privileged apt-get update
    run_privileged apt-get install -y build-essential cmake ninja-build
  elif command -v dnf >/dev/null 2>&1; then
    run_privileged dnf install -y gcc-c++ cmake ninja-build
  elif command -v yum >/dev/null 2>&1; then
    run_privileged yum install -y gcc-c++ cmake ninja-build
  elif command -v pacman >/dev/null 2>&1; then
    run_privileged pacman -S --needed --noconfirm base-devel cmake ninja
  elif command -v zypper >/dev/null 2>&1; then
    run_privileged zypper --non-interactive install gcc-c++ cmake ninja
  elif command -v apk >/dev/null 2>&1; then
    run_privileged apk add build-base cmake ninja
  elif command -v xbps-install >/dev/null 2>&1; then
    run_privileged xbps-install -Sy base-devel cmake ninja
  elif command -v emerge >/dev/null 2>&1; then
    run_privileged emerge dev-build/cmake dev-build/ninja
  else
    fail "No supported package manager found. Install a C++20 compiler, CMake >=3.20, and Ninja manually."
  fi
}

remove_path_block() {
  local profile="$HOME/.profile"
  [[ -f "$profile" ]] || return 0
  local temp; temp="$(mktemp)"
  awk '/^# >>> BelhavenBlade >>>$/{skip=1;next}/^# <<< BelhavenBlade <<<$/{skip=0;next}!skip{print}' "$profile" > "$temp"
  cat "$temp" > "$profile"; rm -f "$temp"
}

uninstall() {
  local binary="$PREFIX/bin/belhavenblade"
  local hosts=("$HOST")
  if [[ "$HOST" == "none" || "$HOST" == "all" ]]; then hosts=(ollama opencode lmstudio omp); fi
  if [[ -x "$binary" ]]; then
    for item in "${hosts[@]}"; do
      if ! "$binary" integrate --host "$item" --remove --adapters "$PREFIX/share/belhavenblade/adapters" --data-dir "$DATA_DIR"; then
        log "Warning: could not update the $item configuration; it was left unchanged."
      fi
    done
  fi
  local manifest="$PREFIX/share/belhavenblade/install-manifest.txt"
  local prefix_real=""
  [[ -d "$PREFIX" ]] && prefix_real="$(cd -- "$PREFIX" && pwd -P)"
  if [[ -f "$manifest" ]]; then
    while IFS= read -r file; do
      [[ -n "$file" ]] || continue
      [[ -e "$file" || -L "$file" ]] || continue
      local parent base candidate
      parent="$(dirname -- "$file")"; base="$(basename -- "$file")"
      if [[ -n "$prefix_real" && -d "$parent" ]]; then
        parent="$(cd -- "$parent" && pwd -P)"; candidate="$parent/$base"
        case "$candidate" in
          "$prefix_real"/*) rm -f -- "$candidate" ;;
          *) log "Skipped external manifest entry: $file" ;;
        esac
      else
        log "Skipped unresolved manifest entry: $file"
      fi
    done < "$manifest"
    rm -f -- "$manifest"
  else
    rm -f -- "$binary"
    log "No install manifest found; only the binary was removed. Review $PREFIX/share/belhavenblade manually."
  fi
  remove_path_block
  if [[ "$PURGE" -eq 1 ]]; then
    if [[ -d "$DATA_DIR" ]]; then
      local data_real home_real
      data_real="$(cd -- "$DATA_DIR" && pwd -P)" || fail "Cannot resolve data directory: $DATA_DIR"
      home_real="$(cd -- "$HOME" && pwd -P)" || fail "Cannot resolve home directory."
      case "$data_real" in ""|"/"|"$home_real") fail "Refusing unsafe data directory: $data_real" ;; esac
      confirm "Permanently delete BelhavenBlade evidence and state at $data_real?" || fail "Purge cancelled."
      rm -rf -- "$data_real"
    else
      log "No evidence directory to purge at $DATA_DIR"
    fi
  fi
  log "Uninstall complete. Timestamped host-configuration backups were preserved."
}

if [[ "$DRY" -eq 1 ]]; then
  cat <<EOF
Platform: linux (${DISTRO}; WSL=${WSL})
Architecture: ${ARCH}; libc: ${LIBC}; shell: Bash ${BASH_VERSION}
Prefix: ${PREFIX}
Data: ${DATA_DIR}
Host: ${HOST}; transport: ${TRANSPORT}; runtime: ${RUNTIME}
Kali everything: ${KALI_ALL}; uninstall: ${UNINSTALL}; purge: ${PURGE}
No changes were made.
EOF
  exit 0
fi
[[ "$UNINSTALL" -eq 1 ]] && { uninstall; exit 0; }

command -v cmake >/dev/null 2>&1 && { command -v c++ >/dev/null 2>&1 || command -v g++ >/dev/null 2>&1 || command -v clang++ >/dev/null 2>&1; } || install_dependencies
command -v cmake >/dev/null 2>&1 || fail "CMake is still unavailable after dependency setup."

if [[ "$KALI_ALL" -eq 1 ]]; then
  [[ "$DISTRO" == "kali" ]] || fail "Refusing to install Kali packages on ${DISTRO}. Use a Kali WSL2/container environment instead."
  command -v apt-get >/dev/null 2>&1 || fail "Kali apt-get was not found."
  log "kali-linux-everything is very large and installs the full Kali tool collection."
  confirm "Install kali-linux-everything now?" || fail "Kali metapackage installation cancelled."
  run_privileged apt-get update
  run_privileged apt-get install -y kali-linux-everything
fi

BUILD_DIR="${TMPDIR:-/tmp}/belhavenblade-build-$(id -u)"
rm -rf -- "$BUILD_DIR"
mkdir -p -- "$BUILD_DIR"
GENERATOR=(); command -v ninja >/dev/null 2>&1 && GENERATOR=(-G Ninja)
log "Building BelhavenBlade from $ROOT"
cmake -S "$ROOT" -B "$BUILD_DIR" "${GENERATOR[@]}" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" -DBELHAVENBLADE_BUILD_TESTS=OFF
cmake --build "$BUILD_DIR" --config Release --parallel
cmake --install "$BUILD_DIR" --config Release
cp -- "$BUILD_DIR/install_manifest.txt" "$PREFIX/share/belhavenblade/install-manifest.txt"

BINARY="$PREFIX/bin/belhavenblade"
[[ -x "$BINARY" ]] || fail "Build completed without the expected binary at $BINARY"
if [[ "$HOST" != "none" ]]; then
  hosts=("$HOST")
  if [[ "$HOST" == "all" ]]; then hosts=(ollama opencode lmstudio omp); fi
  for item in "${hosts[@]}"; do
    args=(integrate --host "$item" --transport "$TRANSPORT" --adapters "$PREFIX/share/belhavenblade/adapters" --data-dir "$DATA_DIR")
    [[ -n "$SCOPE" ]] && args+=(--scope "$SCOPE")
    "$BINARY" "${args[@]}"
  done
fi

PROFILE="$HOME/.profile"
touch "$PROFILE"
if ! grep -Fq '# >>> BelhavenBlade >>>' "$PROFILE"; then
  {
    printf '\n# >>> BelhavenBlade >>>\n'
    printf 'export PATH=%q:"$PATH"\n' "$PREFIX/bin"
    printf '# <<< BelhavenBlade <<<\n'
  } >> "$PROFILE"
fi
DOCTOR_ARGS=(doctor --adapters "$PREFIX/share/belhavenblade/adapters" --data-dir "$DATA_DIR")
[[ -n "$SCOPE" ]] && DOCTOR_ARGS+=(--scope "$SCOPE")
"$BINARY" "${DOCTOR_ARGS[@]}"
log "Installed $BINARY"
log "Open a new shell or add $PREFIX/bin to PATH. See README.md for scope and usage examples."
