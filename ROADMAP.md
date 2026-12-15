# Roadmap

BelhavenBlade 0.1.0 is intentionally a verified vertical slice. Items below are plans, not existing features or compatibility promises.

## 0.1.x — hardening

- Run and publish Linux and native Windows CI results on every change.
- Add recorded parser fixtures, malformed-input fuzzing, and process timeout/truncation tests on both operating systems.
- Add interprocess state locking or move state to a transaction-safe embedded database.
- Enforce concurrency budgets and add cooperative MCP cancellation and progress reporting.
- Expand installer tests across supported distribution families, WSL2, and native Windows.
- Verify the container image and document exact capabilities and reduced-isolation cases.

## 0.2 — broader evidence and adapter coverage

- Add independently versioned adapter packs and validated manifest migrations.
- Generate reviewable adapter candidates from Kali inventories; never mark them supported without execution tests.
- Add constrained generic CLI and manual handoff adapters with clear support states.
- Add incremental parsers, field selection, delta queries, and bounded execution queues.
- Export offline evidence bundles and SARIF where the source data supports it.
- Add network-lab, CTF, vulnerable-web, and authorized-bounty example workspaces with recorded lab fixtures.

## 0.3 — model-aware orchestration

- Add optional planner, executor, verifier, and reporter roles behind replaceable interfaces.
- Add explicit turn, token, time, and target-noise budgets with stopping conditions.
- Validate suspected vulnerabilities through separately authorized reproduction steps.
- Add loop detection, repeated-action detection, and model/context-window configuration.
- Keep deterministic workflows available without an LLM.

## Later

- Semantic/vector retrieval combined with the asset and exploration graph.
- Optional localhost dashboard for tasks, findings, approvals, evidence, and metrics.
- Authenticated remote workers with their own scope enforcement and isolation.
- Reproducible representative assessments comparing task success and model-facing tokens against a naive baseline.

## Release gate for broader claims

A capability moves out of this roadmap only when its implementation, tests, limitations, and documentation are present. No universal token-saving percentage, full Kali coverage, autonomous-agent behavior, or Windows support claim should be published without reproducible evidence.
