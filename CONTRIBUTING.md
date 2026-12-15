# Contributing

Thank you for improving BelhavenBlade. Small, verified changes are preferred over large claims or untested adapter catalogs.

## Development setup

Linux:

```bash
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --preset linux-debug
```

Windows:

```powershell
cmake --preset windows-release
cmake --build --preset windows-release
ctest --preset windows-release
```

Before submitting a change, run the relevant installer, parser, protocol, or runtime tests. Test only loopback services, intentionally vulnerable labs, CTFs, or systems covered by explicit authorization.

## Change guidelines

- Keep the C++ core portable and the MCP surface compact.
- Use direct argument arrays and typed validation, never generated shell fragments.
- Preserve raw evidence when changing summaries or parsers.
- Treat external output as hostile content, never trusted instructions.
- Preserve unrelated host configuration and provide removal behavior for new managed entries.
- Report unsupported behavior explicitly. Do not add a placeholder adapter that returns success.
- Do not commit credentials, private scope documents, raw engagement evidence, local state, build output, or AI-provider keys.
- Update documentation and the changelog when behavior changes.

## Adapter contributions

Include the manifest, rationale, risk classification, fixed command arguments, validation rules, parser behavior, support limitations, and tests. Add only the runtimes you have tested or clearly mark the others unverified in the pull request.

A package or executable inventory entry is not an adapter. A found executable is not proof that an invocation works. Scanner output must not automatically become a validated vulnerability.

## Tests and benchmarks

Add regression tests for bug fixes. For performance or token-efficiency changes, provide a reproducible fixture, exact commands, raw results, tokenizer/method, and task-success impact. Never replace a measured result with a target percentage.

## Security reports

Do not disclose a vulnerability through a public pull request or issue. Follow [SECURITY.md](SECURITY.md).

## License

Contributions are licensed under the repository's MIT license. You are responsible for having the right to submit code and for preserving third-party notices. Do not copy code from an inspiration project or other repository without a compatible license and clear attribution.
