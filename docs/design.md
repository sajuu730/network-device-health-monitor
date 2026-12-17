# Design decisions

## ADR-001: UDP ingress
UDP avoids connection-per-device overhead and models best-effort telemetry. It sacrifices delivery guarantees and ordering. Use authenticated reliable transport if loss is unacceptable. Sequence numbers and kernel drop counters are future work.

## ADR-002: Device-affine worker ownership
A modulo hash maps each device to one single-thread pool. This avoids shared mutable device state and global state locks. The downside is shard skew and no automatic balancing. The I/O thread remains a potential bottleneck.

## ADR-003: Bounded admission
Reject new events when pending work reaches 65,536. Cap distinct device state at one million. This limits memory growth but can lose telemetry during overload. No TTL exists; a long-lived deployment needs eviction and freshness policies.

## ADR-004: Aggregate observability
Counters and histogram buckets use atomics. Scrapes are approximate snapshots under concurrent updates. No high-cardinality device labels. The histogram records accepted events only, so dropped telemetry must be assessed separately.

## Scale-out proposal (not implemented)
Partition by device ID across collector instances; use sequence identifiers, persistent alert outbox, Kafka producer acknowledgments, bounded retries with jitter and a durable DLQ. Measure cross-host p99, memory per device, sustained loss and recovery. For a million devices emitting every 10 seconds, offered rate is 100,000 events/s; the measured prototype cannot yet sustain that rate without loss.
