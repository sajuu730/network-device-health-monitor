# Network Device Health Monitor

[![C++ CI](https://github.com/sajuu730/network-device-health-monitor/actions/workflows/ci.yml/badge.svg)](https://github.com/sajuu730/network-device-health-monitor/actions/workflows/ci.yml)

A C++20 prototype for high-throughput switch telemetry collection, per-device anomaly detection and operational visibility. Built to explore asynchronous networking, bounded concurrency and overload behavior rather than claim production-scale deployment.

## Architecture

```mermaid
flowchart LR
  S[Device simulator] -->|UDP datagrams| I[Boost.Asio reactor]
  I --> V[Validation and admission control]
  V --> W[Device-affine worker shards]
  W --> R[Rolling windows and threshold rules]
  R --> M[Atomic counters and latency histogram]
  M -->|HTTP /metrics| P[Prometheus]
  P --> G[Grafana]
```

One asynchronous I/O thread receives UDP datagrams and dispatches validated events to one of four single-thread worker pools by device ID. Device-affine ownership prevents races on rolling windows and preserves collector arrival order for each device. The global queue admission limit is 65,536 events; device state is capped at 1,000,000 entries. These are configuration constants, not measured capacity guarantees. The latency histogram includes parsing, queueing and rule execution. Metrics are aggregate, avoiding unbounded per-device Prometheus label cardinality.

## Quick start (Linux / WSL)

```bash
sudo apt-get install g++ make cmake libboost-dev python3
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./build/collector 9000 9100 4
```

In another terminal:

```bash
./build/simulator 127.0.0.1 9000 10000 20000 30
curl http://localhost:9100/metrics
```

Collector arguments: UDP port, HTTP port, number of workers. Simulator arguments: hostname, UDP port, device count, target events/sec, duration seconds.

## Docker and observability

```bash
docker compose up --build -d collector prometheus grafana
docker compose run --rm simulator
```

Open Grafana at http://localhost:3000 (default admin/admin; change the password), Prometheus at http://localhost:9090, and collector metrics at http://localhost:9100/metrics. The dashboard is provisioned automatically. Docker and Grafana startup were verified by the subsequent container smoke workflow linked below.

## Wire protocol

One ASCII UDP datagram: `device_id cpu_percent link_errors latency_ms`, e.g. `42 96 12 250`. Device IDs must be positive and CPU must be 0–100; malformed input is rejected. Link errors represent an interval count, not a lifetime counter. The simulator injects an anomaly every 997 events using deterministic random seed 42.

Rules: CPU >= 90%, link errors >= 10, latency >= 200 ms, or latency > 2.5 times the previous rolling average and > 30 ms after eight samples. Each device has a 16-sample ring. Alerts count transitions into an abnormal state; recovery re-arms detection. Alerts increment an aggregate counter and optionally persist to a filesystem outbox for Kafka delivery.

## Reproduce measured results

```bash
python3 benchmarks/run.py
```

See [raw results](benchmarks/results.json). Linux loopback, four workers, 3-second runs:

| Devices | Offered events | Processed | Processed/s | p99 histogram upper bound | Unprocessed |
|---:|---:|---:|---:|---:|---:|
| 10,000 | 60,000 | 60,000 | 19,961 | 1 ms | 0 |
| 50,000 | 150,000 | 150,000 | 49,923 | 1 ms | 0 |
| 100,000 | 300,000 | 271,871 | 90,418 | 2.5 ms | 28,129 |

These are short local runs, not production SLAs. UDP losses may occur before the application sees a datagram. The unprocessed count is sender success minus collector processed count; this is not identical to the application drop metric. p99 is a histogram bucket upper bound for accepted processed events, not exact or end-to-end latency. A later million-device run is documented below.

## Operational tradeoffs and next steps

See [runbook](docs/runbook.md) and [design decisions](docs/design.md). Current scope: local prototype, no TLS/authentication, state expiration, horizontal partitioning, or replay protection. Do not expose ports to untrusted networks. Improve receive batching and parsing, add sequence IDs and kernel-drop instrumentation, then repeat sustained tests across hosts before making production capacity claims.

## Reliability and scale validation

The updated implementation uses allocation-free field parsing via `std::from_chars`, handles fragmented HTTP request headers, and adds concurrent sender integration tests. CI runs GCC, Clang, ASan/UBSan and a Docker Compose smoke test. Historical results above predate these changes; use the CI artifacts for current measurements.

```bash
python3 tests/integration.py
python3 benchmarks/scale.py --devices 1000000 --rate 50000 --seconds 60
```

The million-device scenario has been executed successfully; see the verified results below. Report observed unique devices, sender-to-collector loss, and p99 together. Optional Kafka delivery is implemented through the durable local outbox; benchmark numbers above were measured without it.

## Optional durable Kafka alerts

```bash
docker compose -f compose.yaml -f compose.kafka.yaml up --build -d
docker compose -f compose.yaml -f compose.kafka.yaml run --rm simulator
```

The C++ collector persists alert transitions to a filesystem spool; a separate relay publishes to Kafka with acknowledgment, persisted retry budgets, exponential backoff, jitter and a local durable DLQ. See [delivery semantics and failure modes](docs/alert-delivery.md). Delivery is at-least-once for successfully spooled events; consumer deduplication is required. CI includes relay fault tests and a million-device offered-load scenario; inspect uploaded artifacts for measured results. The verified benchmark below records the observed throughput.

## Verified million-device benchmark

Source: [GitHub Actions run 3, benchmark artifact](https://github.com/sajuu730/network-device-health-monitor/actions/runs/50024349991/artifacts/17102655192), commit `65dfa83`. See [raw JSON](benchmarks/million-device-ci.json).

| Metric | Observed |
|---|---:|
| Unique simulated devices | 1,000,000 |
| Events sent / processed | 3,000,000 / 3,000,000 |
| Throughput | 49,998 events/s |
| p99 collector latency bucket upper bound | 0.1 ms |
| Observed loss | 0% |
| Duration | 60.002 s |
| Workers | 4 |

Linux CI loopback benchmark, optional outbox disabled. This is not a production SLA or end-to-end network latency measurement. [Subsequent successful CI run including container smoke tests](https://github.com/sajuu730/network-device-health-monitor/actions/runs/50025122139).

## Project status and roadmap

Active development. See [ROADMAP.md](ROADMAP.md) and [open engineering issues](https://github.com/sajuu730/network-device-health-monitor/issues). Current benchmark evidence covers a single Linux collector with the optional outbox disabled. Multi-node failover and production network protocol integrations are not yet implemented.
