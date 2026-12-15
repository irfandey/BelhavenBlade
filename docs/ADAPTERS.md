# Adapter SDK and Kali inventory

## Current registry

| Adapter | Purpose | Risk | Parsers |
|---|---|---:|---|
| `core.scope_check` | Validate a target and exercise evidence storage without an external program | low | lines |
| `dns.dig` | Query one allowed DNS record type | low | lines |
| `network.nmap_ping` | Nmap host discovery | low | lines |
| `network.nmap_services` | Bounded Nmap service detection with an optional typed port list | medium | nmap |
| `network.whois` | WHOIS lookup for an authorized host | low | lines |
| `web.curl_headers` | Retrieve HTTP response headers | low | headers |
| `web.curl_body` | Retrieve a bounded HTTP body | low | lines |
| `web.whatweb` | Run WhatWeb against one authorized URL | low | lines |
| `web.nikto` | Run Nikto against one authorized URL | high | lines |
| `web.nuclei` | Run Nuclei JSONL output against one authorized URL | high | jsonl |

Availability means an executable was found on `PATH` for a supported platform. It does not prove that the tool version, runtime, network, or invocation succeeded. A completed scanner result is an observation, not a validated vulnerability.

## Discovery workflow

```bash
belhavenblade adapters --query "service"
belhavenblade inventory
```

Through MCP, call `belhaven_discover`, then `belhaven_describe` with one adapter ID. The description includes the complete manifest, resolved executable when present, and generated input schema.

## Manifest shape

See [`adapter-schema.json`](adapter-schema.json) for a review-oriented JSON Schema. The loader additionally rejects duplicate IDs and parameters, malformed IDs, unsupported risk values, missing required fields, and executables containing path separators.

Minimal built-in example:

```json
{
  "schema_version": 1,
  "id": "core.scope_check",
  "version": "1.0.0",
  "summary": "Validate a target against the active scope.",
  "category": "core",
  "risk": "low",
  "builtin": true,
  "platforms": ["all"],
  "runtimes": ["native"],
  "command": [],
  "target": {"required": true, "kind": "host"},
  "parameters": [],
  "parser": "lines",
  "cache_ttl_seconds": 30,
  "timeout_seconds": 5,
  "output_limit_bytes": 65536
}
```

External executable pattern:

```json
{
  "schema_version": 1,
  "id": "web.example_headers",
  "version": "1.0.0",
  "summary": "Example only: retrieve headers with a fixed curl argument set.",
  "category": "web",
  "risk": "low",
  "executable": "curl",
  "platforms": ["linux", "windows"],
  "runtimes": ["native"],
  "command": ["--silent", "--show-error", "--include", "--max-time", "20"],
  "target": {"required": true, "kind": "url"},
  "parameters": [],
  "parser": "headers",
  "cache_ttl_seconds": 0,
  "timeout_seconds": 30,
  "output_limit_bytes": 524288
}
```

Only add an adapter after testing its actual command. The example above is documentation, not a registered adapter.

### Typed parameters

Supported types are `string`, `integer`, and `boolean`.

- Strings are limited to 4096 bytes, reject control characters, and can require a full regular-expression match.
- Integers support `minimum` and `maximum`.
- Strings and integers can use an `enum` allowlist.
- Unknown input keys are rejected.
- `flag`, `joined`, `value_suffix`, `flag_false`, and `position` control argument-array placement.
- Prefer fixed `command` arguments and enum values over free-form strings.

Never create a parameter that accepts a shell fragment, arbitrary executable, arbitrary output path, or unbounded option string. A target beginning with `-` is rejected to reduce option injection. Each new adapter still needs a tool-specific option-injection review.

### Parsers

- `lines`: generic bounded previews only.
- `nmap`: extracts open TCP/UDP service lines into `open_services`.
- `headers`: retains a small allowlist of security-relevant HTTP response headers.
- `jsonl`: parses bounded Nuclei-like events and selects common fields.

Unknown parser names should be rejected when adding schema enforcement to a pack. The current built-in manifests use only the four values above.

## Adding an adapter safely

1. Read the tool's documentation and license.
2. Choose the lowest accurate risk classification.
3. Use a fixed executable name and fixed command arguments.
4. Define the narrowest typed parameters and defaults.
5. Add native/WSL/container runtimes only when each route is understood.
6. Declare required container capabilities individually.
7. Test timeout, failure, empty output, large output, and hostile output.
8. Add recorded parser fixtures and an authorized loopback/lab integration test.
9. State limitations in the manifest summary and documentation.
10. Verify that failed execution cannot produce a successful finding.

## Kali inventory is not adapter coverage

Generate a local package/executable inventory:

```bash
python3 scripts/kali_inventory.py --output kali-inventory.json
```

Or restrict it to named installed packages:

```bash
python3 scripts/kali_inventory.py --packages nmap curl --output kali-inventory.json
```

The script uses `dpkg-query`; it does not install packages, access the network, generate trusted adapters, or mark executables supported. Its output is review material for future adapter packs.

On Kali, the optional installer flag `--with-kali-everything` installs the actual `kali-linux-everything` package only after confirmation. On non-Kali systems the installer refuses it. Use the Docker image or a separately administered Kali WSL2 installation instead of mixing repositories.

## Container image

Build the curated tools image explicitly:

```bash
docker build -t belhavenblade/kali-tools:0.1.0 docker
```

Then select the container runtime:

```bash
belhavenblade run network.nmap_ping \
  --runtime container \
  --container-image belhavenblade/kali-tools:0.1.0 \
  --scope examples/scope.localhost.json \
  --target 127.0.0.1
```

The image and every container route must be tested in your environment. Container output still records the resolved runtime and follows the same artifact path. Docker bridge networking can reach more than the target unless you add external network policy; BelhavenBlade does not claim egress confinement.
