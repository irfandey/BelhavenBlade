# Authorized example workflows

These examples demonstrate bounded typed execution. They do not prove that a tool is installed or that a target service exists. Missing tools and closed services are reported as failures or observations, not converted into findings.

## Local vulnerable web application

Start an intentionally vulnerable application that you own on `127.0.0.1:3000`, then run:

```bash
belhavenblade workflow \
  --file examples/workflows/localhost_triage.json \
  --scope examples/scope.localhost.json
```

The workflow checks scope and retrieves response headers. It does not exploit the application. Add a separately reviewed validation step only when your lab and authorization permit it.

## Network lab

Copy `examples/scope.lab-network.template.json` to a private working file. Replace the engagement, network, target address, deny rules, and authorization reference. Keep `confirmed: false` until you have verified that the entire range is your isolated lab.

The example workflow targets `192.168.56.10`; change it to your own lab VM before running:

```bash
belhavenblade workflow \
  --file examples/workflows/network_lab.json \
  --scope /secure/path/to/your-lab-scope.json
```

The default template denies `192.168.56.1` as an example of protecting lab infrastructure. Review actual DHCP, gateway, and neighboring systems before any scan.

## Local CTF

For a CTF service bound to loopback:

```bash
belhavenblade workflow \
  --file examples/workflows/ctf_local.json \
  --scope examples/scope.localhost.json
```

This performs a scope check, Nmap host discovery, and one HTTP header request. Nmap must be installed for the second step. If the CTF uses another port or host, create a matching workflow and narrow scope; do not broaden scope to unrelated systems.

## Authorized bug bounty template

`bounty.example` is deliberately a reserved example name, not a real target. Copy `examples/scope.authorized-bounty.template.json` and `examples/workflows/authorized_bounty.json` to private working files.

Before changing `confirmed` to `true`:

1. Read the current program policy and all safe-harbor and automation rules.
2. Record the policy URL and its effective date/version.
3. Replace every example host with an explicitly in-scope host.
4. Add exclusions for out-of-scope hosts, third parties, and prohibited infrastructure.
5. Set appropriate risk approvals and external rate/egress controls.
6. Confirm that the selected tool and request behavior are allowed.

Then run only the reviewed low-risk workflow. BelhavenBlade's allowlist does not override program rules, DNS changes, redirects, or secondary requests made by a tool.

## Findings and reports

Record a finding only after reviewing its evidence. Use `observed`, `inferred`, `validated`, or `unverified` accurately. Include artifact hashes, affected target, reproduction, remediation, and limitations. Export JSON, Markdown, or HTML without embedding raw evidence.

For all examples, keep raw artifacts in a protected local data directory and review them before sharing.
