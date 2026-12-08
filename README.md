# Network Monitor (C / Linux)

A small Linux host monitoring HTTP service written in C. It reads Linux procfs
counters and exposes JSON endpoints plus Prometheus metrics.

## Requirements

- Linux (Ubuntu 22.04/24.04 recommended)
- GCC
- GNU Make
- POSIX threads

## Build

```bash
sudo apt update
sudo apt install -y build-essential
make
```

## Run

```bash
./build/network-monitor 8080
```

The server listens on `0.0.0.0`. For local testing:

```bash
curl http://127.0.0.1:8080/health
curl http://127.0.0.1:8080/system
curl http://127.0.0.1:8080/stats
curl http://127.0.0.1:8080/metrics
```

## Endpoints

- `GET /health`: process health check
- `GET /system`: CPU, memory and uptime JSON
- `GET /stats`: CPU, memory, uptime and per-interface counters JSON
- `GET /metrics`: Prometheus text exposition format

CPU utilization is calculated from the difference between successive reads of
`/proc/stat`. The first sample is therefore 0%. Network counters are cumulative
kernel counters from `/proc/net/dev`; they reset when the interface or host resets.

## Docker

```bash
docker build -t network-monitor:latest .
docker run --rm -p 8080:8080 network-monitor:latest
```

Then test `http://127.0.0.1:8080/metrics`.

## Prometheus

The example `config/prometheus.yml` assumes Prometheus can resolve the service
name `network-monitor` on its Docker/Kubernetes network. Change the target to
the reachable host and port for your deployment.

## Notes and limitations

- Linux-specific: this implementation reads `/proc`.
- This is a learning/demo service, not a hardened production HTTP server.
- It currently supports GET requests and one request per TCP connection.
- Do not expose port 8080 publicly without network restrictions, TLS and
  authentication. Prefer a private subnet or reverse proxy.
- The hostname field in `/system` is currently a placeholder (`linux-host`).
