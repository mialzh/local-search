# syntax=docker/dockerfile:1
ARG BASE_IMAGE=ghcr.io/userver-framework/ubuntu-22.04-userver:latest
FROM ${BASE_IMAGE}

USER root
SHELL ["/bin/bash", "-o", "pipefail", "-c"]

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
       build-essential cmake ninja-build git ca-certificates pkg-config \
       libicu-dev nlohmann-json3-dev gdb curl python3-venv util-linux \
    && rm -rf /var/lib/apt/lists/*

ARG BUILD_JOBS=2
ENV UV_CACHE_DIR="/opt/local-search-uv-cache"
COPY dependency-build /opt/local-search-dev/dependency-build
COPY check /opt/local-search-dev/check
COPY scripts/install-dependencies.sh /opt/local-search-dev/install-dependencies.sh
COPY scripts/check-env.sh /usr/local/bin/local-search-check-env
RUN sed -i 's/\r$//' /opt/local-search-dev/install-dependencies.sh \
       /usr/local/bin/local-search-check-env \
    && chmod +x /opt/local-search-dev/install-dependencies.sh \
       /usr/local/bin/local-search-check-env \
    && BUILD_JOBS="${BUILD_JOBS}" /opt/local-search-dev/install-dependencies.sh \
    && local-search-check-env

ENV HF_HOME="/opt/local-search-model-cache" \
    HF_HUB_DISABLE_TELEMETRY=1
RUN python3 -m venv /opt/local-search-embedding \
    && /opt/local-search-embedding/bin/python -m pip install --no-cache-dir \
       --index-url https://download.pytorch.org/whl/cpu 'torch==2.8.0'

COPY requirements-embedding.txt /opt/local-search-dev/requirements-embedding.txt
RUN /opt/local-search-embedding/bin/python -m pip install --no-cache-dir \
       -r /opt/local-search-dev/requirements-embedding.txt \
    && /opt/local-search-embedding/bin/python -m pip check
RUN /opt/local-search-embedding/bin/python -c \
    'from sentence_transformers import SentenceTransformer; SentenceTransformer("intfloat/multilingual-e5-small", device="cpu")'
ENV HF_HUB_OFFLINE=1
ENV UV_OFFLINE=1

WORKDIR /work
EXPOSE 8080
ENTRYPOINT []
CMD ["sleep", "infinity"]
