#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
IMAGE="${WINAMPSHARP_IMAGE:-winampsharp-dev:local}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"

if ! command -v podman >/dev/null 2>&1; then
    echo "Erreur : Podman est requis mais n'est pas installé." >&2
    exit 127
fi

if [[ "${SKIP_IMAGE_BUILD:-0}" != "1" ]]; then
    podman build --file "${ROOT}/container/Containerfile" --tag "${IMAGE}" "${ROOT}"
fi

RUN=(
    podman run --rm --userns=keep-id
    --volume "${ROOT}:/src:Z"
    --workdir /src
    --env CCACHE_DIR=/src/build/ccache
    "${IMAGE}"
)

"${RUN[@]}" cmake -S /src -B /src/build -G Ninja \
    "-DCMAKE_BUILD_TYPE=${BUILD_TYPE}" -DBUILD_TESTING=ON
"${RUN[@]}" cmake --build /src/build --parallel
"${RUN[@]}" ctest --test-dir /src/build --output-on-failure

echo "Build terminé : ${ROOT}/build/winampsharp"
echo "Lancer l'application avec : ${ROOT}/run.sh"
