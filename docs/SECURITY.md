# Security model and operations

## Intended boundary

BelhavenBlade mediates typed execution for systems you own, isolated labs, CTFs, and explicitly authorized assessments. It is not authorization software, a legal scope database, a complete sandbox, or a guarantee that an external tool behaves safely.

The trusted computing base includes the local operating system, BelhavenBlade binary and manifests, configured runtimes, external tools, host configuration, and anyone who can modify the data directory.

## Controls implemented

### Scope

- A scope must have `schema_version: 1`, a nonempty engagement, `authorization.confirmed: true`, and at least one allow rule.
- Targets are denied by default.
- Deny rules take precedence over allow rules.
- Exact hosts, suffixes, wildcard subdomains, and IPv4/IPv6 CIDRs are supported.
- URL targets allow only HTTP/HTTPS, reject credentials, and compare the extracted authority host.
- Control characters, quoting characters, leading option markers, and malformed DNS names are rejected.

Scope checks run before executable lookup and before native, WSL, or container launch.

### Typed invocation

Manifests define fixed argument arrays and typed parameters. Unknown keys are rejected. Strings have length/control checks and optional full-pattern/enum restrictions. The runner uses `execv` or `CreateProcessW`, not a generated shell command.

This reduces injection risk but does not make every external option safe. Adapter review must consider tool-specific config loading, output files, plugins, templates, redirects, and secondary network requests.

### Approval

Configured risk levels return an approval challenge before tool availability checks or execution. The challenge is derived from engagement, adapter, target, and validated parameters. A human grants it with the separate `approve` CLI command. The model cannot mark the challenge approved through MCP.

Approvals are local JSON records, not signatures, and do not expire automatically in this release. Protect the state directory and reconfirm approvals for a new engagement.

### Process supervision

POSIX uses process groups, nonblocking pipes, polling, timeouts, output limits, and kill fallback. Windows uses pipes, `CreateProcessW`, and Job Objects where available. Container invocations drop capabilities, set `no-new-privileges`, and bound memory, CPU, and PIDs.

These are not equivalent isolation levels. A missing Job Object assignment or container capability is not silently promoted to a stronger sandbox claim.

### HTTP

Loopback is the default. Non-loopback binds require a bearer token. Host and Origin checks reduce simple DNS-rebinding and browser-origin exposure. Request size is bounded.

Bearer comparison is not advertised as constant-time, and HTTP provides no transport encryption. Use a trusted TLS reverse proxy and network policy for any non-loopback deployment.

### Evidence and redaction

Raw stdout/stderr are stored unchanged and addressed by SHA-256. Model-facing previews use common bearer/API-key/password/authorization redaction patterns. Artifact reads verify the hash before returning bytes. Range reads are bounded and paginated.

Redaction is best-effort. Split ranges, unknown formats, encoded secrets, and tool-specific output can evade it. Anyone with raw-read access can retrieve secrets. Restrict MCP and filesystem access, minimize raw retrieval, and review all external disclosures.

### Prompt injection

Summaries label external output as untrusted content. Prompts instruct the model not to follow commands found in evidence. This framing is defense in depth, not a guarantee against model prompt injection. Keep high-risk approval and scope enforcement outside the model.

### Privacy

There is no telemetry client, analytics endpoint, mandatory account, or required cloud service. Optional model discovery uses only `127.0.0.1`. External tools can make their own network requests and may have their own update/telemetry behavior; review and configure each tool separately.

## Important residual risks

1. **DNS and redirects:** matching the supplied hostname does not pin its resolved IP. A DNS answer or redirect can lead an external tool elsewhere.
2. **Secondary requests:** scanners, templates, WHOIS/DNS resolvers, and proxies can contact systems beyond the supplied target.
3. **No enforced egress policy:** Docker bridge networking and native execution are not confined to the scope network.
4. **No global rate/noise limiter:** timeout/output limits do not cap request rate.
5. **Single-writer state:** JSON state has process-local locking only. Use one server process per data directory.
6. **Mutable audit log:** `audit.jsonl` is append-oriented but not signed or tamper-evident.
7. **Local configuration trust:** anyone who can replace manifests or the binary can change behavior. Protect the install prefix.
8. **Approval persistence:** approvals do not expire and rely on local state protection.
9. **Raw evidence sensitivity:** artifacts can include credentials, personal data, and private target information.
10. **Model behavior:** model listing and MCP connectivity do not establish safe or correct tool selection.

## Deployment checklist

- Use a dedicated data directory with user-only permissions and one writer.
- Keep the install prefix and adapter manifests owned by a trusted user.
- Use a fresh scope per engagement with the smallest possible allowlist and explicit deny rules.
- Require approval for high and medium risks where appropriate.
- Start with `core.scope_check`, then low-risk loopback/lab adapters.
- Keep HTTP on loopback. If remote access is essential, add TLS, bearer authentication, firewall policy, and audit monitoring.
- Prefer a separately administered Kali WSL2/container environment for Linux-only tools.
- Add external egress/rate controls when tool behavior could cross scope.
- Back up raw evidence securely and test artifact hash verification.
- Run `doctor`, unit/integration tests, and an authorized lab smoke test after upgrades.

## Reporting and findings

Findings must be `observed`, `inferred`, `validated`, or `unverified`. Severity is `critical`, `high`, `medium`, `low`, or `info`. Evidence IDs must refer to existing artifacts.

No scoring system such as CVSS is inferred automatically. If a report needs CVSS or another score, calculate and document it separately. Scanner observations are not auto-promoted to vulnerabilities, and “no findings recorded” does not demonstrate absence of vulnerabilities.
