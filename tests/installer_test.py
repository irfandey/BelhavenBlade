#!/usr/bin/env python3
"""Exercise the real Bash installer without touching the caller's HOME."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def require(condition, message):
    if not condition:
        raise AssertionError(message)
    print(f"PASS: {message}")


def run(command, env):
    completed = subprocess.run(command, env=env, text=True, capture_output=True)
    if completed.returncode:
        print(completed.stdout, file=sys.stderr)
        print(completed.stderr, file=sys.stderr)
        raise RuntimeError(f"Command failed ({completed.returncode}): {command}")
    return completed


def main():
    source = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]).resolve()
    if os.name != "posix" or not shutil.which("bash"):
        raise SystemExit("This test covers install.sh on Linux. Use CI for the native PowerShell path.")
    for dependency in ("cmake", "c++"):
        if not shutil.which(dependency):
            raise SystemExit(f"Missing test dependency: {dependency}")

    with tempfile.TemporaryDirectory(prefix="belhavenblade-installer-") as temporary:
        work = Path(temporary)
        # A private source copy also avoids writing build metadata into the checkout.
        checkout = work / "source"
        shutil.copytree(source, checkout, ignore=shutil.ignore_patterns(".git", "build"))
        home = work / "home"
        home.mkdir()
        prefix = work / "prefix with spaces"
        data = work / "evidence"
        omp = home / ".omp" / "agent" / "mcp.json"
        omp.parent.mkdir(parents=True)
        omp.write_text(json.dumps({
            "unrelated_root_setting": {"keep": True},
            "mcpServers": {"unrelated": {"type": "stdio", "command": "keep-me"}}
        }) + "\n")

        env = os.environ.copy()
        env["HOME"] = str(home)
        env["BELHAVENBLADE_DATA_DIR"] = str(data)
        env.pop("XDG_STATE_HOME", None)
        base = ["bash", str(checkout / "install.sh"), "--yes", "--offline",
                "--prefix", str(prefix), "--host", "omp"]
        install = base + ["--scope", str(checkout / "examples" / "scope.localhost.json")]

        run(install, env)
        binary = prefix / "bin" / "belhavenblade"
        require(binary.is_file() and os.access(binary, os.X_OK), "user-local binary installation")
        require(binary.parent.is_dir(), "prefix containing spaces is preserved")
        first = omp.read_bytes()
        merged = json.loads(first)
        require(merged["mcpServers"]["unrelated"]["command"] == "keep-me", "existing OMP server survives installation")
        require(merged["unrelated_root_setting"]["keep"] is True, "unrelated root settings survive installation")
        require("belhavenblade" in merged["mcpServers"], "managed OMP entry is installed")
        backups_after_first = set(omp.parent.glob("mcp.json.bak-*"))
        require(len(backups_after_first) == 1, "first merge creates one timestamped backup")

        run(install, env)
        require(omp.read_bytes() == first, "repeat installation is configuration-idempotent")
        require(set(omp.parent.glob("mcp.json.bak-*")) == backups_after_first,
                "repeat installation creates no unnecessary backup")
        profile = (home / ".profile").read_text()
        require(profile.count("# >>> BelhavenBlade >>>") == 1, "repeat installation does not duplicate PATH block")

        execution = run([str(binary), "run", "core.scope_check", "--target", "127.0.0.1",
                         "--scope", str(checkout / "examples" / "scope.localhost.json"),
                         "--adapters", str(prefix / "share" / "belhavenblade" / "adapters"),
                         "--data-dir", str(data)], env)
        result = json.loads(execution.stdout)
        require(result["status"] == "completed", "installed binary executes scoped built-in")
        require((data / "state.json").is_file(), "evidence state exists before uninstall")
        artifact = data / "artifacts" / result["stdout_sha256"][:2] / result["stdout_sha256"]
        require(artifact.is_file(), "raw evidence artifact exists before uninstall")

        uninstall = base + ["--uninstall"]
        run(uninstall, env)
        require(not binary.exists(), "uninstall removes the installed binary")
        remaining = json.loads(omp.read_text())
        require("belhavenblade" not in remaining["mcpServers"], "uninstall removes managed host entry")
        require(remaining["mcpServers"]["unrelated"]["command"] == "keep-me", "uninstall preserves unrelated host entry")
        require(remaining["unrelated_root_setting"]["keep"] is True, "uninstall preserves unrelated root settings")
        require(artifact.is_file() and (data / "state.json").is_file(), "ordinary uninstall preserves evidence")
        require("# >>> BelhavenBlade >>>" not in (home / ".profile").read_text(), "uninstall removes managed PATH block")

        # The second uninstall exercises purge after files are already gone.
        run(base + ["--uninstall", "--purge"], env)
        require(not data.exists(), "explicit confirmed purge removes evidence")
        require(home.is_dir(), "purge never removes the home directory")

    print("All installer tests passed")


if __name__ == "__main__":
    main()
