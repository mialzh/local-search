#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
python=/opt/local-search-embedding/bin/python
if [[ ! -x "$python" ]]; then
    echo 'Open the project in its devcontainer, then run bash run.sh.' >&2
    exit 1
fi

build_dir="$PWD/build-devcontainer"
proto_dir="$build_dir/python-proto"
mkdir -p "$proto_dir"
exec 9>"$build_dir/run.lock"
if ! flock -n 9; then
    echo 'run.sh is already running for this workspace.' >&2
    exit 1
fi

cmake -S . -B "$build_dir" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_SERVER=ON -DBUILD_TESTING=ON \
    -DUSERVER_PIP_USE_UV=ON
cmake --build "$build_dir" --target local_search --parallel "${BUILD_JOBS:-2}"
"$python" -m grpc_tools.protoc -I contracts \
    --python_out="$proto_dir" --grpc_python_out="$proto_dir" contracts/embedding.proto

for port in 50051 8080; do
    if (echo >"/dev/tcp/127.0.0.1/$port") 2>/dev/null; then
        echo "Port $port is already in use." >&2
        exit 1
    fi
done

pids=()
cleanup() {
    if (( ${#pids[@]} )); then
        kill -TERM "${pids[@]}" 2>/dev/null || true
        wait "${pids[@]}" 2>/dev/null || true
    fi
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

# Prefer freshly generated stubs over files left by a manual setup.
PYTHONPATH="$proto_dir:$PWD/embedding_service" "$python" -u -m server &
pids+=("$!")

echo 'Waiting for the embedding service on 127.0.0.1:50051...'
"$python" - "${pids[0]}" <<'PY'
import os
import sys
import time

import grpc

pid = int(sys.argv[1])
deadline = time.monotonic() + 90
with grpc.insecure_channel("127.0.0.1:50051") as channel:
    ready = grpc.channel_ready_future(channel)
    while time.monotonic() < deadline:
        try:
            os.kill(pid, 0)
        except ProcessLookupError:
            sys.exit("The embedding service exited during startup.")
        try:
            ready.result(timeout=1)
        except grpc.FutureTimeoutError:
            continue
        break
    else:
        sys.exit("Timed out waiting for the embedding service.")
PY

echo 'Starting the HTTP server at http://localhost:8080 (Ctrl+C to stop both services).'
"$build_dir/local_search" -c configs/static_config.yaml &
pids+=("$!")

if wait -n "${pids[@]}"; then
    echo 'A server exited. Stopping the other server.' >&2
    exit 1
else
    exit "$?"
fi
