# Support and verification matrix

Last updated: 2026-12-15.

“Verified” means the listed build and tests actually ran in that environment. “Implemented, unverified” means source or automation exists but must not be read as a compatibility guarantee.

## Build and runtime

| Environment | Status | Evidence / boundary |
|---|---|---|
| Debian 12, x86-64, GCC 12.2, CMake/Ninja | Verified locally | Clean Debug and Release builds, unit/MCP/process integration suites, installed-binary smoke test, and full installer lifecycle passed in the packaging environment |
| Debian/Ubuntu with GCC or Clang | Implemented, unverified beyond the row above | `apt-get` dependency path; CI targets Ubuntu |
| Kali Linux | Implemented, unverified | Native adapters and explicit `kali-linux-everything` guard; no Kali runtime test performed here |
| Fedora/RHEL-compatible | Implemented, unverified | `dnf`/`yum` dependency paths |
| Arch-based | Implemented, unverified | `pacman` dependency path |
| openSUSE | Implemented, unverified | `zypper` dependency path |
| Alpine/musl | Implemented, unverified | `apk` dependency path; C++ runtime compatibility must be tested |
| Void Linux | Implemented, unverified | `xbps-install` dependency path |
| Gentoo | Implemented, unverified | `emerge` dependency path |
| Native Windows 10/11, MSVC or Clang | Implemented, unverified locally | Conditional C++20 process/network code, PowerShell installer, and Windows CI included |
| Windows Git Bash/MSYS2/Cygwin | Delegation implemented, unverified | Delegates to `install.ps1`; not treated as native Linux |
| WSL2 | Detection/routing implemented, unverified | Requires an explicit distribution and tool availability checks |
| Docker/container | Routing implemented, unverified | Curated Dockerfile included; image build and tool behavior must be verified |
| macOS | Unsupported installer | Some portable C++ may compile, but no installer or tested support is claimed |

A green GitHub Actions run changes only the environments it actually exercises. It does not verify every distribution, external tool version, model, WSL distribution, or container configuration.

## Test suites

### Unit

Covers SHA-256 known vectors, URL normalization, lookalike loopback rejection, forbidden targets, IPv4/IPv6/CIDR/domain scope behavior, deny precedence, artifact deduplication and integrity reads, raw-versus-redacted retrieval, registry discovery, built-in execution, caching, typed-parameter rejection, and approval challenges.

### Black-box integration

Covers stdio initialization and current discovery, the sorted eight-tool surface, progressive discovery/description, scoped execution, caching, artifact ranges, out-of-scope errors, graph/finding/report flows with execution timelines, resources, prompts, workflows, host merge/idempotency/removal, Ollama handoff, current and legacy HTTP calls, required HTTP headers, and hostile Origin/Host rejection. Real local Python fixtures also verify timeout cleanup, output truncation, and a descendant holding output pipes after its parent exits.

### Installer

`tests/installer_test.py` exercises a temporary user-local installation, repeat installation, configuration preservation, managed-entry removal, evidence-preserving uninstall, and explicit purge. The complete lifecycle passed on the verified Debian 12 environment, including an install prefix containing spaces. It runs the real installer and therefore needs a working local C++ build toolchain.

### Not yet covered adequately

- Native Windows process timeout, truncation, Unicode, and cancellation behavior.
- Real WSL2 and Docker tool execution.
- Every external adapter against recorded and live lab fixtures.
- Model-specific tool-calling behavior and context-window detection.
- Crash recovery with multiple processes sharing a data directory.
- Representative token/task-success benchmarks.
- GUI, interactive, physical-hardware, and unsupported-tool handoffs.

## Dependency and tool diagnostics

`belhavenblade doctor` returns `degraded` when no scope is loaded or no adapters are present. Discovery remains available without a scope; execution is denied. `--probe-models` makes only loopback requests and never interprets a model list as proof of tool calling.

`belhavenblade inventory` distinguishes registered adapters from executables currently found on `PATH`. A found executable is not a successful compatibility test.

## Upgrade and rollback

Reinstalling builds and replaces the same managed files. Host configuration receives a backup before replacement. There is no automatic state-schema migration or one-command binary rollback in 0.1.0.

Before an upgrade:

1. Stop all BelhavenBlade processes using the data directory.
2. Back up the data directory and host configurations.
3. Build and run tests for the target revision.
4. Install the new revision.
5. Run `belhavenblade doctor` and a `core.scope_check` smoke test.

To roll back, restore the prior installed binary/adapters from your own verified release archive and restore compatible state/configuration backups. Do not overwrite newer evidence with an older backup.
