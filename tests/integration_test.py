#!/usr/bin/env python3
"""Black-box MCP, HTTP, CLI, and host-configuration regression tests."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

BINARY = Path(sys.argv[1]).resolve()
ROOT = Path(sys.argv[2]).resolve()
SCOPE = ROOT / "examples" / "scope.localhost.json"
ADAPTERS = ROOT / "adapters"


def require(condition, message):
    if not condition:
        raise AssertionError(message)
    print(f"PASS: {message}")


class StdioClient:
    def __init__(self, data_dir, adapters=ADAPTERS):
        self.process = subprocess.Popen(
            [str(BINARY), "serve", "--transport", "stdio", "--adapters", str(adapters),
             "--data-dir", str(data_dir), "--scope", str(SCOPE)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1)
        self.counter = 0

    def request(self, method, params=None):
        self.counter += 1
        message = {"jsonrpc": "2.0", "id": self.counter, "method": method}
        if params is not None:
            message["params"] = params
        self.process.stdin.write(json.dumps(message) + "\n")
        self.process.stdin.flush()
        line = self.process.stdout.readline()
        require(bool(line), f"stdio response for {method}")
        response = json.loads(line)
        require("error" not in response, f"JSON-RPC success for {method}: {response.get('error', '')}")
        return response["result"]

    def tool(self, name, arguments=None, success=True):
        result = self.request("tools/call", {"name": name, "arguments": arguments or {}})
        if success:
            require(not result.get("isError"), f"tool success for {name}: {result}")
        else:
            require(result.get("isError"), f"tool rejection for {name}")
        return result.get("structuredContent", {})

    def close(self):
        self.process.stdin.close()
        self.process.wait(timeout=10)
        errors = self.process.stderr.read()
        require(self.process.returncode == 0, f"clean stdio shutdown: {errors}")


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def http_json(port, body, headers=None, path="/mcp"):
    request = urllib.request.Request(
        f"http://127.0.0.1:{port}{path}", data=json.dumps(body).encode(),
        headers={"Content-Type": "application/json", **(headers or {})}, method="POST")
    with urllib.request.urlopen(request, timeout=5) as response:
        return response.status, json.loads(response.read()), dict(response.headers)


def main():
    with tempfile.TemporaryDirectory(prefix="belhavenblade-integration-") as temporary:
        temp = Path(temporary)
        client = StdioClient(temp / "stdio-data")
        initialized = client.request("initialize", {"protocolVersion": "2025-11-25", "capabilities": {}, "clientInfo": {"name": "test", "version": "1"}})
        require(initialized["protocolVersion"] == "2025-11-25", "legacy MCP initialization")
        discovered = client.request("server/discover")
        require("2026-07-28" in discovered["supportedVersions"], "current stateless MCP discovery")
        require(discovered["_meta"]["io.modelcontextprotocol/serverInfo"]["name"] == "BelhavenBlade", "current discovery server identity")
        tools = client.request("tools/list")["tools"]
        require(len(tools) == 8, "compact eight-tool MCP surface")
        require(tools == sorted(tools, key=lambda item: item["name"]), "deterministic sorted tool list")
        adapters = client.tool("belhaven_discover", {"query": "scope"})["adapters"]
        require(any(item["id"] == "core.scope_check" for item in adapters), "progressive discovery finds scope checker")
        description = client.tool("belhaven_describe", {"adapter": "core.scope_check"})
        require(description["input_schema"]["additionalProperties"] is False, "typed adapter schema")
        execution = client.tool("belhaven_execute", {"adapter": "core.scope_check", "target": "127.0.0.1"})
        require(execution["status"] == "completed", "scoped built-in execution")
        require(execution["stdout_artifact"] == execution["stdout_sha256"], "artifact identity is SHA-256")
        cached = client.tool("belhaven_execute", {"adapter": "core.scope_check", "target": "127.0.0.1"})
        require(cached["cache_hit"] is True, "cache avoids duplicate work")
        chunk = client.tool("belhaven_result", {"artifact_id": execution["stdout_artifact"], "offset": 2, "max_bytes": 40})
        require(chunk["offset"] == 2 and len(chunk["text"]) <= 40, "bounded artifact range retrieval")
        denied = client.tool("belhaven_execute", {"adapter": "core.scope_check", "target": "192.0.2.1"}, success=False)
        require(denied["error"]["code"] == "out_of_scope", "out-of-scope MCP execution is denied")
        asset = client.tool("belhaven_graph", {"action": "add_asset", "asset": {"target": "127.0.0.1", "labels": {"role": "lab"}}})
        require(asset["asset_id"].startswith("asset_"), "asset graph insertion")
        finding = client.tool("belhaven_graph", {"action": "add_finding", "finding": {
            "title": "Example unverified observation", "description": "Test fixture only",
            "classification": "unverified", "severity": "info", "target": "127.0.0.1",
            "evidence": [execution["stdout_artifact"]], "remediation": "No action; test fixture"}})
        require(finding["classification"] == "unverified", "finding classification is preserved")
        query = client.tool("belhaven_graph", {"action": "query", "query": "fixture"})
        require(query["returned"] >= 1, "lexical graph retrieval")
        report = client.tool("belhaven_report", {"format": "markdown"})
        require("Example unverified observation" in report["text"], "Markdown report contains recorded finding")
        require("Execution timeline" in report["text"] and "core.scope_check" in report["text"],
                "Markdown report contains execution timeline")
        json_report = client.tool("belhaven_report", {"format": "json"})
        require(json_report["timeline"] and json_report["timeline"][0]["platform"],
                "JSON report records execution platform and timeline")
        html_report = client.tool("belhaven_report", {"format": "html"})
        require("Asset coverage" in html_report["text"] and "Execution timeline" in html_report["text"],
                "HTML report contains coverage and timeline")
        resources = client.request("resources/list")["resources"]
        require(len(resources) == 4, "MCP resource listing")
        scope_resource = client.request("resources/read", {"uri": "belhaven://scope"})
        require("localhost-example" in scope_resource["contents"][0]["text"], "MCP scope resource")
        prompt = client.request("prompts/get", {"name": "finding_review", "arguments": {"title": "test"}})
        require("Never call scanner output" in prompt["messages"][0]["content"]["text"], "MCP review prompt")
        workflow = client.tool("belhaven_workflow", {"steps": [{"adapter": "core.scope_check", "target": "localhost"}]})
        require(workflow["steps"][0]["status"] == "completed", "deterministic workflow execution")
        client.close()

        # Real process supervision fixtures use only the local Python runtime.
        process_adapters = temp / "process-adapters"
        process_adapters.mkdir()
        python_name = "python" if os.name == "nt" else "python3"

        def process_fixture(adapter_id, code, timeout_seconds=5, output_limit=65536):
            manifest = {
                "schema_version": 1, "id": adapter_id, "version": "1.0.0",
                "summary": "Local process regression fixture", "category": "test", "risk": "low",
                "executable": python_name, "platforms": ["linux", "windows"], "runtimes": ["native"],
                "command": ["-c", code], "target": {"required": False, "kind": "host"},
                "parameters": [], "parser": "lines", "cache_ttl_seconds": 0,
                "timeout_seconds": timeout_seconds, "output_limit_bytes": output_limit
            }
            (process_adapters / f"{adapter_id}.json").write_text(json.dumps(manifest))

        process_fixture("test.timeout", "import time; time.sleep(30)", timeout_seconds=1)
        process_fixture("test.truncate", "import os; os.write(1, b'x' * 4096)", timeout_seconds=10, output_limit=1024)
        process_fixture("test.descendant", "import subprocess, sys; subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(30)']); print('parent exited', flush=True)", timeout_seconds=1)
        processes = StdioClient(temp / "process-data", process_adapters)
        timed_out = processes.tool("belhaven_execute", {"adapter": "test.timeout"})
        require(timed_out["timed_out"] is True and timed_out["status"] == "timeout", "native process timeout and cleanup")
        truncated = processes.tool("belhaven_execute", {"adapter": "test.truncate"}, success=False)
        require(truncated["output_truncated"] is True and truncated["raw_bytes"] <= 1024,
                "native process output bound and truncation reporting")
        descendant = processes.tool("belhaven_execute", {"adapter": "test.descendant"})
        require(descendant["timed_out"] is True and descendant["duration_ms"] < 10000,
                "descendant holding output pipes cannot hang the runner")
        processes.close()

        # Host configuration merge is idempotent and preserves an unrelated server.
        omp = temp / "omp.json"
        omp.write_text(json.dumps({"mcpServers": {"unrelated": {"type": "stdio", "command": "keep-me"}}}) + "\n")
        integrate = [str(BINARY), "integrate", "--host", "omp", "--transport", "stdio", "--config", str(omp),
                     "--adapters", str(ADAPTERS), "--data-dir", str(temp / "data"), "--scope", str(SCOPE)]
        subprocess.run(integrate, check=True, capture_output=True, text=True)
        first = omp.read_bytes()
        subprocess.run(integrate, check=True, capture_output=True, text=True)
        require(omp.read_bytes() == first, "host integration is idempotent")
        merged = json.loads(first)
        require(merged["mcpServers"]["unrelated"]["command"] == "keep-me", "host integration preserves unrelated MCP servers")
        require(merged["mcpServers"]["belhavenblade"]["type"] == "stdio", "OMP stdio configuration")
        subprocess.run(integrate + ["--remove"], check=True, capture_output=True, text=True)
        removed = json.loads(omp.read_text())
        require("belhavenblade" not in removed["mcpServers"] and "unrelated" in removed["mcpServers"],
                "uninstall removes only the BelhavenBlade host entry")
        opencode = temp / "opencode.jsonc"
        subprocess.run([str(BINARY), "integrate", "--host", "opencode", "--config", str(opencode),
                        "--adapters", str(ADAPTERS), "--data-dir", str(temp / "data")], check=True, capture_output=True)
        require("belhavenblade" in json.loads(opencode.read_text())["mcp"]["servers"], "OpenCode v2 configuration")
        ollama = subprocess.run([str(BINARY), "integrate", "--host", "ollama", "--dry-run"],
                                check=True, capture_output=True, text=True)
        handoff = json.loads(ollama.stdout)
        require(handoff["managed_configuration"] is False and handoff["config_changed"] is False,
                "Ollama handoff does not invent an MCP host configuration")

        # Real Streamable HTTP checks for both legacy and current protocol flows.
        port = free_port()
        http = subprocess.Popen([str(BINARY), "serve", "--transport", "http", "--bind", "127.0.0.1", "--port", str(port),
                                 "--adapters", str(ADAPTERS), "--data-dir", str(temp / "http-data"), "--scope", str(SCOPE)],
                                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True)
        try:
            for _ in range(60):
                try:
                    with urllib.request.urlopen(f"http://127.0.0.1:{port}/health", timeout=0.3) as response:
                        if response.status == 200:
                            break
                except Exception:
                    time.sleep(0.1)
            else:
                raise AssertionError("HTTP server did not become ready")
            legacy_initialize = {"jsonrpc": "2.0", "id": 1, "method": "initialize",
                                 "params": {"protocolVersion": "2025-11-25"}}
            status, response, _ = http_json(port, legacy_initialize)
            require(status == 200 and response["result"]["protocolVersion"] == "2025-11-25", "legacy Streamable HTTP initialization")
            for hostile in ({"Origin": "http://localhost.attacker.example"},
                            {"Origin": "http://127.0.0.1.attacker.example"},
                            {"Host": "[::1].attacker.example"}):
                try:
                    http_json(port, legacy_initialize, hostile)
                    raise AssertionError(f"Lookalike HTTP authority was accepted: {hostile}")
                except urllib.error.HTTPError as error:
                    require(error.code == 403, f"HTTP rejects lookalike authority: {hostile}")
            status, response, _ = http_json(port, legacy_initialize, {"Origin": "http://[::1]:3000"})
            require(status == 200, "HTTP accepts an exact bracketed IPv6 loopback Origin")
            headers = {"MCP-Protocol-Version": "2026-07-28", "Mcp-Method": "server/discover"}
            status, response, response_headers = http_json(port, {"jsonrpc": "2.0", "id": 2, "method": "server/discover"}, headers)
            require(status == 200 and "capabilities" in response["result"], "current stateless Streamable HTTP discovery")
            require(response_headers.get("MCP-Protocol-Version") == "2026-07-28", "HTTP protocol response header")
            try:
                http_json(port, {"jsonrpc": "2.0", "id": 3, "method": "tools/list"},
                          {"MCP-Protocol-Version": "2026-07-28", "Mcp-Method": "wrong/method"})
                raise AssertionError("Mismatched Mcp-Method was accepted")
            except urllib.error.HTTPError as error:
                require(error.code == 400, "HTTP rejects mismatched current-protocol method header")
                require(json.loads(error.read())["error"]["code"] == -32020, "header mismatch uses the MCP error code")
            current_call = {"jsonrpc": "2.0", "id": 4, "method": "tools/call",
                            "params": {"name": "belhaven_status", "arguments": {}}}
            status, response, _ = http_json(port, current_call,
                {"MCP-Protocol-Version": "2026-07-28", "Mcp-Method": "tools/call", "Mcp-Name": "belhaven_status"})
            require(status == 200 and response["result"]["structuredContent"]["server"]["serverInfo"]["name"] == "BelhavenBlade",
                    "current HTTP tool call with Mcp-Name")
            try:
                http_json(port, current_call, {"MCP-Protocol-Version": "2026-07-28", "Mcp-Method": "tools/call"})
                raise AssertionError("Missing Mcp-Name was accepted")
            except urllib.error.HTTPError as error:
                require(error.code == 400, "HTTP requires Mcp-Name for named current-protocol calls")
        finally:
            http.terminate()
            http.wait(timeout=10)

        completed = subprocess.run([str(BINARY), "run", "core.scope_check", "--scope", str(SCOPE), "--target", "localhost",
                                    "--adapters", str(ADAPTERS), "--data-dir", str(temp / "cli-data")],
                                   capture_output=True, text=True)
        require(completed.returncode == 0 and json.loads(completed.stdout)["status"] == "completed", "direct CLI execution")
        doctor = subprocess.run([str(BINARY), "doctor", "--adapters", str(ADAPTERS), "--data-dir", str(temp / "doctor-data")],
                                capture_output=True, text=True, check=True)
        require(json.loads(doctor.stdout)["status"] == "degraded", "doctor honestly reports missing scope")

    print("All integration tests passed")


if __name__ == "__main__":
    main()
