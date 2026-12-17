# Operations runbook

- Health: GET /health verifies HTTP responsiveness, not downstream durability.
- Throughput: compare simulator sent count with telemetry_processed_total after draining. Compare received with processed, invalid, dropped and pending.
- High pending or p99: reduce offered load, inspect CPU and worker skew, repeat benchmark with alternate worker count.
- UDP loss: inspect OS UDP receive errors and socket buffer limits (Linux `netstat -su` or `/proc/net/snmp`); collect before/after deltas. Do not assume all loss is application admission rejection.
- Invalid traffic: check field ranges and protocol version compatibility. Keep ports on trusted networks.
- Alert spikes: inspect simulator anomaly injection and thresholds. Current alerts are counters, not notifications.
- Shutdown: SIGTERM closes ingress, stops HTTP and drains posted worker tasks. In-flight kernel datagrams can be lost.
- Recovery: restart loses rolling windows and counters; state persistence is not implemented.
