#!/usr/bin/env python3
"""Inventory installed dpkg packages/executables; never claim adapter support."""
import argparse
import datetime
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

BIN_DIRECTORIES = ("/bin/", "/sbin/", "/usr/bin/", "/usr/sbin/")


def dpkg(*arguments):
    completed = subprocess.run(["dpkg-query", *arguments], text=True, capture_output=True)
    if completed.returncode:
        raise RuntimeError(completed.stderr.strip() or "dpkg-query failed")
    return completed.stdout


def installed_packages():
    output = dpkg("-W", "-f=${binary:Package}\t${Version}\n")
    packages = []
    for line in output.splitlines():
        name, separator, version = line.partition("\t")
        if separator and name:
            packages.append((name, version))
    return packages


def selected_packages(names):
    packages = []
    for name in names:
        version = dpkg("-W", "-f=${Version}", name).strip()
        packages.append((name, version))
    return packages


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--packages", nargs="+", help="Only inventory these installed package names")
    parser.add_argument("--output", type=Path, help="Write JSON here instead of stdout")
    args = parser.parse_args()
    if not shutil.which("dpkg-query"):
        parser.error("dpkg-query was not found. Run this on Kali/Debian or another dpkg-based system.")

    try:
        packages = selected_packages(args.packages) if args.packages else installed_packages()
        records = []
        for name, version in sorted(packages):
            executables = set()
            for line in dpkg("-L", name).splitlines():
                if not line.startswith(BIN_DIRECTORIES):
                    continue
                path = Path(line)
                if path.is_file() and os.access(path, os.X_OK):
                    executables.add(str(path))
            records.append({
                "package": name,
                "version": version,
                "executables": sorted(executables),
                "support_status": "inventory_only",
                "adapter_generated": False
            })
    except (RuntimeError, OSError) as error:
        print(f"Inventory failed: {error}", file=sys.stderr)
        return 2

    report = {
        "schema_version": 1,
        "generated_at": datetime.datetime.now(datetime.timezone.utc).isoformat(),
        "source": "dpkg-query and local executable checks",
        "packages": records,
        "package_count": len(records),
        "executable_count": sum(len(record["executables"]) for record in records),
        "warning": "Inventory is not adapter coverage. Executables are not marked compatible, safe, or supported until a reviewed typed adapter and tests exist."
    }
    rendered = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.write_text(rendered)
        print(f"Wrote {args.output}")
    else:
        print(rendered, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
