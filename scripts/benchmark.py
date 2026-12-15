#!/usr/bin/env python3
"""Reproducible local payload/cache fixture; no universal savings claim."""
import argparse
import datetime
import json
from pathlib import Path
import platform
import subprocess
import tempfile
import time


def compact(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=False).encode()


def estimate_tokens(byte_count):
    return (byte_count + 3) // 4


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--source", type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    binary = args.binary.resolve()
    source = args.source.resolve()
    if not binary.is_file():
        parser.error(f"Binary not found: {binary}")

    with tempfile.TemporaryDirectory(prefix="belhavenblade-benchmark-") as temporary:
        process = subprocess.Popen([
            str(binary), "serve", "--transport", "stdio",
            "--adapters", str(source / "adapters"), "--data-dir", temporary,
            "--scope", str(source / "examples" / "scope.localhost.json")
        ], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1)
        counter = 0

        def request(method, params=None):
            nonlocal counter
            counter += 1
            message = {"jsonrpc": "2.0", "id": counter, "method": method}
            if params is not None:
                message["params"] = params
            process.stdin.write(json.dumps(message) + "\n")
            process.stdin.flush()
            line = process.stdout.readline()
            if not line:
                raise RuntimeError("MCP server closed stdout: " + process.stderr.read())
            response = json.loads(line)
            if "error" in response:
                raise RuntimeError(response["error"])
            return response["result"]

        def tool(name, arguments):
            result = request("tools/call", {"name": name, "arguments": arguments})
            if result.get("isError"):
                raise RuntimeError(result)
            return result["structuredContent"]

        try:
            manifests = []
            for path in sorted((source / "adapters").glob("*.json")):
                manifests.append(json.loads(path.read_text()))
            full_schema_bytes = len(compact(manifests))

            started = time.perf_counter()
            discovery = tool("belhaven_discover", {"limit": 50})
            discovery_seconds = time.perf_counter() - started
            progressive_schema_bytes = len(compact(discovery))

            started = time.perf_counter()
            execution = tool("belhaven_execute", {"adapter": "core.scope_check", "target": "127.0.0.1"})
            cold_execution_seconds = time.perf_counter() - started
            stdout = tool("belhaven_result", {"artifact_id": execution["stdout_artifact"],
                                               "max_bytes": 1048576, "redact": False})["text"]
            stderr = tool("belhaven_result", {"artifact_id": execution["stderr_artifact"],
                                               "max_bytes": 1048576, "redact": False})["text"]
            raw_output_bytes = len((stdout + stderr).encode())
            compact_result_bytes = len(compact(execution))

            started = time.perf_counter()
            cached = tool("belhaven_execute", {"adapter": "core.scope_check", "target": "127.0.0.1"})
            cached_execution_seconds = time.perf_counter() - started
            if not cached.get("cache_hit"):
                raise RuntimeError("The fixture's second execution did not hit the cache")

            def reduction(baseline, optimized):
                return None if baseline == 0 else 1.0 - (optimized / baseline)

            report = {
                "schema_version": 1,
                "generated_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
                "fixture": "core.scope_check against 127.0.0.1",
                "belhavenblade_version": "0.1.0",
                "platform": platform.platform(),
                "python": platform.python_version(),
                "adapter_count": len(manifests),
                "network_used": False,
                "tokenizer": None,
                "token_estimate_method": "ceil(UTF-8 bytes / 4); not a model tokenizer",
                "measurements": {
                    "all_full_manifests_bytes": full_schema_bytes,
                    "compact_discovery_bytes": progressive_schema_bytes,
                    "raw_stdout_stderr_bytes": raw_output_bytes,
                    "compact_execution_result_bytes": compact_result_bytes,
                    "discovery_seconds": discovery_seconds,
                    "cold_execution_seconds": cold_execution_seconds,
                    "cached_execution_seconds": cached_execution_seconds,
                    "schema_payload_reduction": reduction(full_schema_bytes, progressive_schema_bytes),
                    "execution_payload_reduction": reduction(raw_output_bytes, compact_result_bytes),
                    "all_full_manifests_estimated_tokens": estimate_tokens(full_schema_bytes),
                    "compact_discovery_estimated_tokens": estimate_tokens(progressive_schema_bytes),
                    "raw_output_estimated_tokens": estimate_tokens(raw_output_bytes),
                    "compact_result_estimated_tokens": estimate_tokens(compact_result_bytes)
                },
                "task_success_measured": False,
                "notes": [
                    "One tiny local fixture is not a representative assessment.",
                    "Compact metadata can be larger than tiny raw output; negative reduction is valid.",
                    "MCP host envelopes and model-specific tokenization are excluded.",
                    "No universal token, cost, or performance improvement is claimed."
                ]
            }
        finally:
            if process.stdin:
                process.stdin.close()
            process.wait(timeout=10)
            errors = process.stderr.read()
            if process.returncode:
                raise RuntimeError(f"MCP server exited with {process.returncode}: {errors}")

    rendered = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.write_text(rendered)
        print(f"Wrote {args.output}")
    else:
        print(rendered, end="")


if __name__ == "__main__":
    main()
