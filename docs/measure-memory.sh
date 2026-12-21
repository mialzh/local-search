#!/usr/bin/env bash
# Run after building the project and stopping run.sh in the Dev Container.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/build-devcontainer"
for port in 8080 50051; do
    if (echo >"/dev/tcp/127.0.0.1/$port") 2>/dev/null; then
        echo "Stop the service on port $port first." >&2
        exit 1
    fi
done
work=$(mktemp -d)
echo "Temporary collection and logs: $work"
cd "$work"
ln -s "$root/web" web
PYTHONPATH="$build/python-proto:$root/embedding_service" \
    /opt/local-search-embedding/bin/python -u -m server &
grpc_pid=$!
trap 'kill ${http_pid:-} "$grpc_pid" 2>/dev/null || true' EXIT
for i in {1..90}; do
    kill -0 "$grpc_pid"
    if (echo >/dev/tcp/127.0.0.1/50051) 2>/dev/null; then break; fi
    if (( i == 90 )); then echo "gRPC startup timed out" >&2; exit 1; fi
    sleep 1
done
"$build/local_search" -c "$root/configs/static_config.yaml" >server.log 2>&1 &
http_pid=$!
base=http://127.0.0.1:8080
for i in {1..30}; do
    kill -0 "$http_pid" || { tail server.log; exit 1; }
    if curl -fs "$base/health" >/dev/null; then break; fi
    sleep 1
done
curl -fsS "$base/health" >/dev/null
snapshot() {
    sleep 1
    echo "$1 (KiB)"
    ps -o pid,comm,rss -p "$http_pid,$grpc_pid"
}
snapshot empty
for file in "$root"/examples/documents/*.txt; do
    curl -fsS -F "file=@$file" "$base/documents" >/dev/null
done
snapshot indexed
for route in search search/vector; do
    curl -fsSG --data-urlencode 'q=умные указатели' -d limit=5 "$base/$route" >/dev/null
done
snapshot queried
