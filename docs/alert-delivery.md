# Durable alert delivery (optional Linux deployment)

The C++ collector writes each alert transition as a unique JSON file, fsyncs it, renames atomically and syncs the directory. A single Python relay publishes to Kafka using a device key and idempotent producer. This keeps broker network latency out of the collector, although synchronous disk writes still affect the alerting worker.

The relay removes an event only after acknowledgment, persists failed-attempt counters, applies exponential backoff with jitter, and writes exhausted or invalid events to a durable local dead-letter directory. A crash between Kafka acknowledgment and deletion may produce duplicates; consumers should deduplicate by event_id. Kafka producer idempotence is not end-to-end exactly-once delivery.

Run with:
    docker compose -f compose.yaml -f compose.kafka.yaml up --build -d
    docker compose -f compose.yaml -f compose.kafka.yaml run --rm simulator
    docker compose -f compose.yaml -f compose.kafka.yaml logs relay

This is a single-broker development deployment, not HA. The DLQ is filesystem-based so it works even when Kafka is offline. Monitor free disk space, spool age and telemetry_outbox_errors_total. Alert writes can fail when disk fills; the counter makes this visible but does not guarantee recovery of that alert. Spool retention and quotas require operational policy. Do not run multiple relays on different hosts sharing the volume. Do not use docker compose down -v if pending alerts must survive.

Replay requires operator review: recover the event from the DLQ wrapper and atomically restore its original event_id.json to the spool after fixing the broker. Do not edit active spool files. Temporary files from interrupted writes may be inspected and removed after stopping the collector.
