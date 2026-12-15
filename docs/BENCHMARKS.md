# Benchmarks and token accounting

## No universal savings claim

BelhavenBlade 0.1.0 does not publish a 70% token reduction, a representative task-success result, or a cost-saving claim. The design targets efficiency, but results depend on the model tokenizer, client envelope, adapter output, cache behavior, and assessment workflow.

## Reproducible local fixture

Build the server, then run:

```bash
python3 scripts/benchmark.py \
  --binary build/linux-debug/belhavenblade \
  --source . \
  --output benchmark-results.json
```

The script uses the dependency-free `core.scope_check` adapter and a fresh temporary data directory. It records:

- Full adapter-manifest bytes for a naive all-schema baseline.
- Compact discovery bytes for the same registry.
- Raw stdout/stderr bytes from a real built-in execution.
- Serialized compact execution-result bytes.
- A cache-hit result and elapsed times.
- Naive four-byte token estimates, clearly labeled as estimates.
- Version, platform, adapter count, and fixture identity.

It does not send data to a model or network service and does not measure task success.

## Interpreting the output

The all-schema baseline serializes all ten full adapter manifests. Progressive discovery serializes compact adapter metadata. This measures schema payload size, not the actual tokens consumed by a particular MCP host, which may add its own envelope and formatting.

The raw-output baseline is the sum of captured stdout and stderr. The compact result includes metadata, summary, hashes, and other fields and can therefore be larger than raw output for a tiny fixture. That is a valid result, not a failed benchmark. Savings become plausible only when output is large and previews remain bounded; this must be measured with representative fixtures.

Cache measurements use the process-local cache and do not include a cold server restart. Elapsed times from one small run are smoke-test data, not statistically meaningful performance benchmarks.

## Representative assessment protocol

Before claiming a percentage, publish a repeatable comparison with:

1. Fixed target lab snapshots and authorization scope.
2. Fixed adapter/tool versions and recorded outputs.
3. The same model, tokenizer, decoding settings, host, and prompts.
4. A naive arm exposing all full schemas and returning raw output.
5. A BelhavenBlade arm using progressive discovery, compact results, artifacts, and caching.
6. Multiple independent trials and reported variance.
7. Exact input/output token counts from the selected tokenizer or provider.
8. Task success graded independently from output length.
9. Verified-finding precision/recall and human validation effort.
10. Failures, timeouts, cache hits, retries, and unsupported operations.

Report:

```text
token_reduction = 1 - (belhaven_total_tokens / naive_total_tokens)
```

Also report absolute tokens and success rates. A reduction is not acceptable if it materially reduces task success or hides evidence needed for verification.

## Current server metrics

`belhaven_status` exposes cumulative counters for executions, denied executions, cache hits, retained raw bytes, serialized compact-response bytes, and deduplicated observations.

These counters are operational hints:

- They are stored locally and are not tokenizer-specific.
- Cached responses increment cache hits but not every byte counter.
- `raw_bytes` counts retained output after the configured output cap, not bytes discarded after truncation.
- `model_facing_bytes` measures the compact execution response, not the entire MCP envelope.
- Metrics are not per-agent billing or verified cost measurements.

## Fixture and result integrity

Commit benchmark scripts and fixture manifests, but do not commit private target evidence or credentials. A published result should include the exact command, source revision, environment, raw JSON result, and any aggregation script. Never replace an unfavorable measurement with an aspirational target.
