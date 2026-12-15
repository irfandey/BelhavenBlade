# Architecture

## Design rule

BelhavenBlade keeps the MCP surface small and moves variability into versioned adapter manifests. The model sees compact capability metadata first, then one schema, then a bounded result. Raw evidence is never replaced by a summary.

## Request and execution flow

```text
MCP host
  |
  | JSON-RPC over stdio or POST /mcp
  v
BladeServer
  |-- tools, resources, prompts, protocol headers
  v
BladeRegistry ---- Adapter JSON manifests
  |
  v
BladeRunner
  |-- target normalization and BladeScope checks
  |-- typed parameter validation
  |-- approval challenge, when configured
  |-- native / WSL / Docker routing
  |-- timeout, output bound, and process cleanup
  v
BladeProof / Store
  |-- raw stdout and stderr artifacts, addressed by SHA-256
  |-- compact, redacted model-facing summary
  |-- execution, observation, asset, finding, and audit records
  v
Report generator or bounded artifact read
```

Scope and approval checks happen before executable resolution or process launch. High-risk approval challenges bind the engagement, adapter ID, exact target, and validated parameters.

## Source map

| Component | Main files | Responsibility |
|---|---|---|
| Protocol and application | `src/server.cpp` | JSON-RPC, MCP methods, HTTP, reports, host configuration |
| CLI | `src/main.cpp` | Serve, diagnose, discover, execute, approve, report, integrate |
| Scope | `src/scope.cpp` | Authorization declaration, allow/deny matching, limits |
| Registry | `src/registry.cpp` | Manifest validation, discovery, executable availability |
| Runner | `src/runner.cpp` | Typed arguments, process APIs, routing, parsing, caching |
| Evidence and state | `src/store.cpp` | Atomic JSON state, audit JSONL, immutable artifacts |
| Utilities | `src/util.cpp` | SHA-256, paths, time, redaction, target normalization |
| Adapters | `adapters/*.json` | Fixed command arguments and typed user parameters |

## Token-efficiency mechanisms

The implementation uses algorithms and data layouts rather than a promised percentage:

1. **Progressive disclosure:** eight stable MCP tools replace one schema per external program.
2. **Ranked compact discovery:** adapter results include only ID, version, summary, category, risk, availability, and runtimes.
3. **On-demand schemas:** `belhaven_describe` loads one complete manifest and typed schema.
4. **Bounded summaries:** preview lines and characters are capped; structured parsers extract selected Nmap, HTTP-header, and JSONL fields.
5. **Externalized evidence:** original output stays in artifacts, with hash, offset, limit, and next-offset reads.
6. **Deduplication:** identical artifact bytes share a hash; repeated observation identities are counted.
7. **Short-lived caching:** only manifests with a positive `cache_ttl_seconds` use the process-local response cache.
8. **Deterministic workflows:** bounded sequences avoid a model call for orchestration itself.

Metrics count retained raw bytes and the compact execution response's serialized bytes. They are byte metrics, not tokenizer-specific measurements. `estimated_tokens` is only a rough four-characters-per-token helper and is not a published benchmark result.

## Process model

### POSIX

The runner uses `fork` and `execv` with an argument vector. stdout and stderr have separate nonblocking pipes drained through `poll`. Each child receives a process group. Timeout or output truncation kills the group and then the child as a fallback.

### Windows

The Windows path builds a mutable UTF-16 command line for `CreateProcessW`, quotes each argument, uses separate inherited pipes, and assigns the child to a Job Object with kill-on-close when available. Reader threads drain both pipes. Shared truncation state is atomic and output sizes are mutex-protected.

A Windows Job Object or a POSIX process group is process supervision, not a complete sandbox. Container isolation depends on the image and Docker configuration.

### WSL and containers

WSL invokes `wsl.exe --distribution NAME --exec PROGRAM ...`. Containers use `docker run --rm --init`, drop all capabilities, enable `no-new-privileges`, and apply memory, CPU, and PID limits. Only manifest-declared capabilities are added back.

Scope is checked before either route. This does not inspect DNS results, redirects, proxies, container-side network activity, or secondary targets chosen by the external tool.

## State and evidence

The data directory contains:

```text
state.json
state.json.tmp-*          # short-lived atomic-write temporary files
artifacts/AB/FULL_HASH    # first two hash characters, then full SHA-256
audit.jsonl
```

`state.json` records schema version, assets, observations, findings, executions, approvals, artifact metadata, and metrics. Updates use copy-back rollback plus a temporary-file rename. Artifact reads recompute SHA-256 before returning bytes.

This release uses **process-local mutexes only**. Two server processes sharing one data directory can lose updates. Use one writer per data directory or separate directories. An embedded transactional database is roadmap work.

The audit file is append-oriented by convention, not cryptographically signed or protected against an administrator editing it. Back up the whole data directory for an offline evidence copy.

## Host configuration

Host integration is a separate write path. It reads plain JSON, preserves unrelated entries, creates a randomized backup before replacement, and atomically writes the merged document. Commented OpenCode JSONC is returned as a manual merge rather than being parsed destructively.

## Deliberate boundaries

- No real planner, researcher, coder, verifier, or reporter agents yet.
- No vector database or semantic ranking.
- No live output streaming to MCP, cancellation method, or progress notifications.
- `max_concurrency` is loaded and reported but a global queue is not implemented.
- No remote-worker transport, scope signing, or distributed rate limiter.
- No direct-tool schema explosion mode.
- No GUI dashboard or SARIF exporter.
