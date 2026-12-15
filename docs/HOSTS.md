# Host and model integration

BelhavenBlade separates **model runtimes** from **MCP hosts**. Ollama and LM Studio can provide local models; an MCP-capable host is still required to call BelhavenBlade tools.

## Configuration paths

| Host | Linux default | Windows default | Managed shape |
|---|---|---|---|
| OpenCode | `$XDG_CONFIG_HOME/opencode/opencode.jsonc`, or `~/.config/opencode/opencode.jsonc` | `%APPDATA%\opencode\opencode.jsonc` | Current `mcp.servers`; legacy direct `mcp` when detected |
| LM Studio | `~/.lmstudio/mcp.json` | `%USERPROFILE%\.lmstudio\mcp.json` | `mcpServers` |
| OMP | `~/.omp/agent/mcp.json` | `%USERPROFILE%\.omp\agent\mcp.json` | `mcpServers` |
| Ollama | None | None | Loopback model probe and manual MCP-host handoff |

Use `--config PATH` with one explicit host to override a path. It cannot be combined with `--host all` or the Ollama handoff.

## stdio entries

```bash
belhavenblade integrate --host omp \
  --transport stdio \
  --scope /absolute/path/to/scope.json
```

The generated command contains absolute paths to the current BelhavenBlade executable, adapter directory, data directory, and optional scope. Restart or reload the host after changing its configuration.

OpenCode uses a local `command` array. OMP uses `type: stdio`, `command`, and `args`. LM Studio entries omit the explicit type.

## Streamable HTTP entries

Start the server first:

```bash
belhavenblade serve --transport http \
  --bind 127.0.0.1 --port 8765 \
  --scope /absolute/path/to/scope.json
```

Then generate a host entry:

```bash
belhavenblade integrate --host opencode \
  --transport http --url http://127.0.0.1:8765/mcp
```

OpenCode uses `type: remote`; OMP uses `type: http`. The host entry contains only the URL. If you set `BELHAVENBLADE_TOKEN` on the server, configure the host's supported bearer-header mechanism yourself. Do not put bearer tokens in a URL or commit them to a host configuration.

The HTTP listener has no server-initiated SSE stream in this release; `GET /mcp` returns 405. The old 2024 HTTP+SSE transport is not provided.

## Ollama

```bash
belhavenblade integrate --host ollama
```

This performs a loopback request to `127.0.0.1:11434/api/tags` and returns model names when available. It writes no Ollama configuration. Configure OpenCode, OMP, or LM Studio as the MCP host, connect that host to your Ollama-backed model using the host's own settings, and verify tool-calling behavior separately.

`belhavenblade doctor --probe-models` probes both Ollama and LM Studio on loopback. No remote provider is contacted.

## Preservation and backups

For plain JSON:

- Unrelated keys and MCP servers are retained.
- Repeating the same integration does not rewrite the file or create duplicate entries.
- A randomized `.bak-*` copy is created before an actual replacement or managed-entry removal.
- Writes use a temporary file and atomic replacement.

Existing OpenCode JSONC that contains comments or other non-JSON syntax is **not modified**. The command returns the entry to merge manually. Newly created OpenCode files and existing plain JSON are merged automatically.

## Removal

```bash
belhavenblade integrate --host omp --remove
belhavenblade integrate --host opencode --config /path/to/opencode.jsonc --remove
```

Only the `belhavenblade` managed entry is removed. Backups and unrelated settings remain. The Ollama handoff has no managed entry, so removal is a no-op with an explanatory result.

## Host smoke test

After reloading the host:

1. Ask it to list BelhavenBlade tools; exactly eight should be visible.
2. Call `belhaven_status` and confirm the expected scope and adapter directory.
3. Call `belhaven_discover` with `scope`.
4. Describe and execute `core.scope_check` against `127.0.0.1` using the loopback example scope.
5. Confirm the returned artifact can be read with `belhaven_result`.

If the model runtime lists a model but tool calls fail, troubleshoot the host/model tool-calling configuration; BelhavenBlade does not mark tool calling as verified from a model list alone.
