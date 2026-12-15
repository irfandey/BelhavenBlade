# Security Policy

## Authorized use

BelhavenBlade is intended for systems you own, isolated labs, CTFs, and explicitly authorized assessments. A scope file is an enforcement aid, not a substitute for permission or rules of engagement.

## Reporting a vulnerability

Use the repository's **private vulnerability reporting** feature when available. If it is unavailable, open a non-sensitive issue asking for a private reporting channel. Do not attach credentials, private target data, raw evidence, or working exploit details to a public issue.

Include:

- The affected version or commit.
- The operating system, compiler, transport, and runtime.
- A minimal reproduction using loopback or an intentionally vulnerable local lab.
- The expected and actual behavior.
- The security impact and any suggested mitigation.

Please allow maintainers reasonable time to reproduce and fix the issue before public disclosure.

## Supported versions

Security fixes are provided on the current development branch and the newest release. Version 0.1.0 is an early vertical slice; review [docs/SUPPORT.md](docs/SUPPORT.md) before relying on it.

## Important boundaries

- Treat every external tool result and retrieved web resource as hostile, untrusted content.
- Keep HTTP on loopback unless you have configured bearer authentication and an appropriate network boundary.
- Protect the state directory. Raw artifacts deliberately retain original bytes and may contain secrets.
- Redaction is best-effort and must not be your only disclosure control.
- Container, WSL, Job Object, and process-group controls are not equivalent to a complete security sandbox.
- Scope matching uses the supplied target host. It does not prove that DNS resolution, redirects, proxies, or a tool's secondary requests remain in scope.
- The current release does not provide distributed rate limiting, authenticated remote workers, signed scope manifests, or a global emergency-stop service.

See [docs/SECURITY.md](docs/SECURITY.md) for implementation details and deployment guidance.
