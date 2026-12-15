# Changelog

All notable changes are recorded here. The format follows Keep a Changelog, and versions use semantic versioning.

## [0.1.0] - 2026-12-15

### Added

- C++20 MCP server with eight compact meta-tools, resources, and prompts.
- Newline-delimited stdio and Streamable HTTP request handling.
- Legacy initialization and current stateless discovery, including strict current HTTP method/name headers.
- Ten curated JSON adapters with typed parameters and native, WSL, and container routing.
- Confirmed target scopes, deny rules, CIDR/domain matching, and out-of-band high-risk approval.
- Direct process execution with timeouts, output bounds, stdout/stderr separation, and process cleanup.
- SHA-256 evidence artifacts, hash-verified range reads, redacted previews, caching, and local audit events.
- Local asset, observation, finding, coverage, and lexical query records.
- JSON, Markdown, and standalone HTML reports.
- OpenCode, LM Studio, and OMP configuration merge/removal with backups.
- Ollama and LM Studio loopback model discovery and an explicit Ollama MCP-host handoff.
- Linux/Bash and native Windows installer entrypoints with repair, uninstall, and optional purge.
- Unit, black-box integration, installer, and reproducible benchmark tooling.
- Linux and Windows GitHub Actions workflows and tagged-release packaging.

### Security

- No generated shell command interpolation.
- Non-loopback HTTP binding requires a bearer token.
- HTTP Origin and Host checks reject loopback lookalike authorities.
- Existing host configuration is preserved; commented JSONC is not overwritten.
- Kali packages are refused on non-Kali Linux distributions.

### Known limitations

- This release is not an autonomous multi-agent system.
- Retrieval is lexical, not semantic or vector based.
- The curated registry does not cover every Kali tool.
- State uses JSON files and process-local locking rather than a multi-process embedded database.
- Configured concurrency limits are recorded but not yet enforced as a global execution queue.
- MCP cancellation, progress notifications, and the 2024 HTTP+SSE transport are not implemented.
- Native Windows, WSL, and container paths require their own successful CI or local verification before deployment.
- No representative token-reduction or task-success benchmark result is claimed.
