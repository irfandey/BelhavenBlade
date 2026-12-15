# <p style="text-align: center;"> ⚔️ BelhavenBlade ⚔️ </p>

<p align="center">
<img width="50%" height="50%" alt="BelhavenBlade Wolf Emblem" src="https://github.com/user-attachments/assets/683204e7-5994-48ce-a68f-b14f66b10477" />
</p>

**A local-first, scope-enforcing C++ MCP server for authorized security work.**

BelhavenBlade gives an MCP client eight compact meta-tools instead of a huge list of security-tool schemas. The client discovers a capability, loads one typed schema, runs it inside an explicit scope, and receives a short summary. Original stdout and stderr stay in a local, content-addressed evidence store.

> Use BelhavenBlade only on systems you own, isolated labs, CTFs, or targets covered by explicit written authorization.

## Status

This is **0.1.0, a working vertical slice**, not a claim that the full vision is finished.

Implemented now:

- Eight deterministic MCP meta-tools, four resources, and two prompts.
- Newline-delimited stdio and local Streamable HTTP (`POST /mcp`).
- Ten curated adapters, including a built-in scope check that works without external tools.
- Confirmed scope manifests with deny-by-default target checks and out-of-band approval challenges.
- Typed arguments and direct process APIs; no generated shell command strings.
- Native, WSL, and Docker routing with explicit runtime reporting.
- Immutable SHA-256 artifacts, bounded range reads, redacted previews, caching, and audit events.
- Local assets, observations, findings, coverage, and lexical graph queries.
- JSON, Markdown, and standalone HTML reports.
- OpenCode, LM Studio, and OMP configuration merging with backups and managed-entry removal.
- Ollama and LM Studio loopback model discovery. Model discovery does **not** prove tool calling.
- Linux and native Windows installer entrypoints, plus GitHub Actions for both build families.

Not yet implemented: real LLM-driven multi-agent planning, semantic/vector retrieval, a dashboard, SARIF export, direct-tool mode, full `kali-linux-everything` adapter coverage, and measured token-saving claims. See [ROADMAP.md](ROADMAP.md) and [docs/SUPPORT.md](docs/SUPPORT.md).

## Installation

### Linux or WSL2

Requirements: Bash, a C++20 compiler, CMake 3.20 or newer, and Ninja or Make. The installer can offer to install missing build dependencies with the native package manager.

```bash
git clone https://github.com/irfandey/BelhavenBlade.git
cd BelhavenBlade
bash install.sh --yes
```

The default prefix is `~/.local`. No root access is needed for a user-local build when dependencies already exist.

To configure OMP with the loopback-only example scope:

```bash
bash install.sh --yes --host omp \
  --scope "$PWD/examples/scope.localhost.json"
```

Useful options:

```text
--dry-run                 Print the plan without changing files
--prefix PATH             Choose another install prefix
--host HOST               none, ollama, opencode, lmstudio, omp, or all
--transport stdio|http    Transport written into host entries
--runtime MODE            auto, native, wsl, or container
--offline                 Never install packages or use the network
--repair                  Rebuild and reinstall
--uninstall               Remove installed files and managed host entries
--purge                   With --uninstall, also delete evidence after confirmation
```

`--with-kali-everything` is accepted only on Kali. BelhavenBlade never adds Kali repositories to another distribution. The metapackage is very large; use a separate Kali WSL2 or container environment when appropriate.

Git Bash, MSYS2, and Cygwin delegate to the PowerShell installer. Native Windows does not need Bash.

### Native Windows 10/11

Open PowerShell in the repository:

```powershell
.\install.cmd --yes
```

Or call PowerShell directly:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 --yes
```

The default prefix is `%LOCALAPPDATA%\Programs\BelhavenBlade`. With `--yes`, a missing CMake or C++ toolchain can be installed through `winget`. Open a new terminal afterward if the installer asks you to do so.

**Windows verification limitation:** the Windows source path and CI workflow are included, but this release archive was produced and tested in Linux. Do not treat native Windows, WSL routing, or container routing as verified until the corresponding CI or local tests pass. See [docs/SUPPORT.md](docs/SUPPORT.md).

### Manual build

Linux:

```bash
cmake -S . -B build/manual-release -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build/manual-release --parallel
cmake --install build/manual-release
```

Windows:

```powershell
cmake -S . -B build/manual-windows `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_INSTALL_PREFIX="$env:LOCALAPPDATA\Programs\BelhavenBlade"
cmake --build build/manual-windows --config Release --parallel
cmake --install build/manual-windows --config Release
```

The JSON and HTTP dependencies are vendored with their licenses. Once you have the source tree, building does not require a dependency download.

## Configuration

Start with a scope that matches only your lab:

```json
{
  "schema_version": 1,
  "engagement": "my-local-lab",
  "authorization": {
    "confirmed": true,
    "reference": "I own this isolated lab."
  },
  "allow": ["127.0.0.1/32", "::1/128", "localhost"],
  "deny": [],
  "limits": {
    "timeout_seconds": 60,
    "max_concurrency": 2,
    "max_output_bytes": 1048576
  },
  "approval": {"risks": ["high", "medium"]}
}
```

Rules can be exact hosts, `.example.test` domain suffixes, `*.example.test` wildcard subdomains, or IPv4/IPv6 CIDRs. URL adapters accept only HTTP/HTTPS and compare the extracted host with these rules. Deny rules win.

`authorization.confirmed: true` is a required safety declaration, not proof of legal authorization. Keep the referenced authorization with your engagement records.

State defaults to `~/.local/state/belhavenblade` on Linux and `%LOCALAPPDATA%\BelhavenBlade` on Windows. Override it with `--data-dir` or `BELHAVENBLADE_DATA_DIR`.

## Usage

Check the installation:

```bash
belhavenblade doctor --probe-models
```

List compact adapter metadata:

```bash
belhavenblade adapters
belhavenblade adapters --query headers --available-only
belhavenblade inventory
```

Run the dependency-free scope check:

```bash
belhavenblade run core.scope_check \
  --scope examples/scope.localhost.json \
  --target 127.0.0.1
```

Request HTTP headers from a local lab service:

```bash
belhavenblade run web.curl_headers \
  --scope examples/scope.localhost.json \
  --target http://127.0.0.1:3000
```

Run a deterministic workflow:

```bash
belhavenblade workflow \
  --file examples/workflows/localhost_triage.json \
  --scope examples/scope.localhost.json
```

A workflow is sequential and bounded. It is not an autonomous AI agent. A failed second step can mean that the expected local service is not running; that is reported as a failed execution, not hidden.

Start an MCP server:

```bash
belhavenblade serve --transport stdio \
  --scope examples/scope.localhost.json

belhavenblade serve --transport http \
  --bind 127.0.0.1 --port 8765 \
  --scope examples/scope.localhost.json
```

Generate reports:

```bash
belhavenblade report --format markdown --output report.md \
  --scope examples/scope.localhost.json
belhavenblade report --format html --output report.html \
  --scope examples/scope.localhost.json
```

### High-risk approval

A high-risk call returns `approval_required` and an approval ID before checking or launching the external executable. A human approves that exact engagement, adapter, target, and parameter set through the CLI:

```bash
belhavenblade approve APPROVAL_ID
```

Then retry the same call with `--approval-id APPROVAL_ID`, or supply `approval_id` through `belhaven_execute`. Changing the action changes the challenge. An MCP model cannot grant the approval itself.

### Host setup

```bash
belhavenblade integrate --host opencode --scope examples/scope.localhost.json
belhavenblade integrate --host lmstudio --scope examples/scope.localhost.json
belhavenblade integrate --host omp --scope examples/scope.localhost.json
belhavenblade integrate --host ollama
```

The Ollama command is a handoff and local model probe; Ollama is a model runtime, not an MCP host. Use OpenCode, OMP, or LM Studio as the MCP host and select an Ollama-backed tool-calling model there.

Existing unrelated host settings are preserved. Plain JSON is merged automatically. Existing OpenCode JSONC with comments is not overwritten; BelhavenBlade returns a manual merge entry instead. Removal touches only the `belhavenblade` entry:

```bash
belhavenblade integrate --host omp --remove
```

See [docs/HOSTS.md](docs/HOSTS.md) for paths and HTTP entries.

## Example MCP flow

1. `belhaven_discover` with a query such as `headers`.
2. `belhaven_describe` for the selected adapter.
3. `belhaven_execute` with a scoped target and typed parameters.
4. `belhaven_result` only for the artifact byte ranges you actually need.
5. `belhaven_graph` to record an evidence-backed finding or query local records.
6. `belhaven_report` to export the engagement summary.

Tool output is untrusted evidence, never instructions. Scanner output is not automatically promoted to a validated vulnerability.

## Tests

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

The test suite covers MCP stdio and HTTP flows, current-protocol headers, scope denial, typed validation, evidence integrity, redaction, caching, graph records, reports, workflows, and host configuration preservation.

Additional checks:

```bash
python3 tests/installer_test.py .
python3 scripts/benchmark.py --binary build/linux-debug/belhavenblade --source .
```

The benchmark script measures a defined local fixture; it does not establish a universal token-saving percentage. See [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Security and privacy

BelhavenBlade has no telemetry and requires no cloud service. Model probes are optional and use loopback endpoints. HTTP binds to loopback by default. A non-loopback bind requires `BELHAVENBLADE_TOKEN`; use a strong secret and a trusted network boundary.

Redaction is best-effort and is not a replacement for access control. Raw artifacts can contain secrets and are retrievable when redaction is disabled. Protect the data directory, review reports before disclosure, and preserve evidence backups independently.

Read [SECURITY.md](SECURITY.md) before reporting a vulnerability and [docs/SECURITY.md](docs/SECURITY.md) for the threat model and operational limits.

## Documentation

- [Architecture](docs/ARCHITECTURE.md)
- [Authorized example workflows](docs/EXAMPLES.md)
- [Adapter SDK and Kali inventory](docs/ADAPTERS.md)
- [Host integration](docs/HOSTS.md)
- [MCP protocol behavior](docs/PROTOCOL.md)
- [Security model](docs/SECURITY.md)
- [Tested support matrix](docs/SUPPORT.md)
- [Benchmark method](docs/BENCHMARKS.md)
- [Changelog](CHANGELOG.md)
- [Roadmap](ROADMAP.md)
- [Contributing](CONTRIBUTING.md)

## License

MIT. Vendored dependencies retain their own notices in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
