#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
IMAGE="${WINAMPSHARP_IMAGE:-winampsharp-dev:local}"

if ! command -v podman >/dev/null 2>&1; then
    echo "Erreur : Podman est requis mais n'est pas installé." >&2
    exit 127
fi

if [[ "${SKIP_IMAGE_BUILD:-0}" != "1" ]]; then
    podman build --file "${ROOT}/container/Containerfile" --tag "${IMAGE}" "${ROOT}"
fi

podman run --rm -it --userns=keep-id \
    --volume "${ROOT}:/src:Z" \
    --workdir /src \
    --env CCACHE_DIR=/src/build/ccache \
    "${IMAGE}" /bin/bash
