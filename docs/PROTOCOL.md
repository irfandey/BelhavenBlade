# MCP and protocol behavior

## Transports

### stdio

The server reads one JSON-RPC 2.0 object per line and writes one compact JSON response per line. Notifications receive no response. Messages larger than 16 MiB are rejected. Content-Length framing and JSON-RPC batch arrays are not implemented.

```bash
belhavenblade serve --transport stdio --scope examples/scope.localhost.json
```

### Streamable HTTP

The server accepts JSON-RPC requests at `POST /mcp` and exposes `GET /health`. `GET /mcp` returns 405 because this release does not provide a server-initiated SSE stream. Notifications receive HTTP 202. Normal JSON-RPC responses use `application/json`.

```bash
belhavenblade serve --transport http --bind 127.0.0.1 --port 8765 \
  --scope examples/scope.localhost.json
```

This is not an implementation of the old 2024-11-05 HTTP+SSE endpoint flow. Although legacy version identifiers can be negotiated by the JSON-RPC handler, do not infer support for a transport that is not present.

## Versions and discovery

The server recognizes these version identifiers:

- `2026-07-28`
- `2025-11-25`
- `2025-06-18`
- `2025-03-26`
- `2024-11-05`

Legacy clients use `initialize` with `protocolVersion`; the response contains `protocolVersion`, `serverInfo`, and capabilities. Current stateless clients can use `server/discover`, whose result contains `resultType: complete`, `supportedVersions`, capabilities, instructions, TTL/cache metadata, and server identity under `_meta`.

Version support here refers to the implemented request shapes, not every optional MCP feature. Cancellation, progress notifications, subscriptions, list-change notifications, elicitation, sampling, and JSON-RPC batching are not implemented.

## Current HTTP headers

For `2026-07-28` requests, require:

```text
MCP-Protocol-Version: 2026-07-28
Mcp-Method: <exact JSON-RPC method>
```

Named methods additionally require `Mcp-Name`:

| Method | Body value that must equal `Mcp-Name` |
|---|---|
| `tools/call` | `params.name` |
| `resources/read` | `params.uri` |
| `prompts/get` | `params.name` |

Missing or mismatched headers return HTTP 400 with MCP error code `-32020`. Built-in tool names and resource URIs are ASCII. Base64-sentinel names are not decoded and therefore fail the exact comparison rather than being silently interpreted.

Example:

```bash
curl --silent --show-error http://127.0.0.1:8765/mcp \
  -H 'Content-Type: application/json' \
  -H 'MCP-Protocol-Version: 2026-07-28' \
  -H 'Mcp-Method: server/discover' \
  --data '{"jsonrpc":"2.0","id":1,"method":"server/discover"}'
```

## HTTP protections

- The default bind is `127.0.0.1`.
- A non-loopback bind refuses to start without `BELHAVENBLADE_TOKEN`.
- When configured, `Authorization: Bearer TOKEN` is required.
- Host and Origin checks accept exact loopback authorities, not prefixes such as `localhost.attacker.example`.
- `BELHAVENBLADE_ALLOW_HOST` can name one additional exact Host header when deliberately deploying behind a controlled boundary.
- Request bodies are limited to 16 MiB.

Bearer authentication does not add TLS. Use loopback or a correctly configured trusted reverse proxy/TLS boundary. Do not expose the listener directly to an untrusted network.

## Methods

Implemented JSON-RPC methods:

- `ping`
- `server/discover`
- `initialize`
- `tools/list`
- `tools/call`
- `resources/list`
- `resources/read`
- `prompts/list`
- `prompts/get`
- `notifications/*` are acknowledged by no response

Unknown methods return `-32601`. Invalid requests return `-32600`; invalid parameters return `-32602`; parse failures return `-32700` on stdio.

### Eight tools

- `belhaven_describe`
- `belhaven_discover`
- `belhaven_execute`
- `belhaven_graph`
- `belhaven_report`
- `belhaven_result`
- `belhaven_status`
- `belhaven_workflow`

Tool listing is sorted by name. Execution errors are returned as MCP tool results with `isError: true` and a structured error code where possible. JSON-RPC protocol errors remain JSON-RPC errors.

### Resources

- `belhaven://status`
- `belhaven://scope`
- `belhaven://adapters`
- `belhaven://findings`
- `belhaven://artifact/<64-character-sha256>` for a bounded redacted read

### Prompts

- `authorized_recon(goal)`
- `finding_review(title)`

Prompts reinforce scope and evidence discipline but are not a security boundary; the runner performs actual scope and approval checks.

## Response metadata

Current-protocol result responses include `io.modelcontextprotocol/serverInfo` in `_meta`. Discovery is marked public/cacheable for 60 seconds; tool/resource/prompt listings are private with a 60-second TTL; resource reads use `cacheScope: private` and `ttlMs: 0` because local state can change.
