# Engineering roadmap

## Verified baseline
- GCC and Clang builds, unit and concurrent integration tests.
- ASan/UBSan validation, container smoke checks.
- Single-node million-device simulated benchmark; see README and raw evidence.

## Next milestones (planned)
1. Distributed ingestion: deterministic routing, multiple collectors, membership changes and failover tests.
2. Network integration: authenticated gNMI and SNMPv3 adapters with fixtures, counter normalization and timeouts.
3. Deployment: Kubernetes manifests, probes, resource limits and explicit device-affinity strategy.
4. Reliability: ThreadSanitizer, broker integration and outage recovery tests, bounded spool retention.
5. Performance: cross-host tests, CPU/RSS profiling, packet loss attribution, repeatable sustained runs with alert persistence enabled.

## Release gate
A stable release requires green CI, documented limitations, verified deployment instructions and reproducible benchmark artifacts for the exact release revision. No future milestone is represented as completed.
