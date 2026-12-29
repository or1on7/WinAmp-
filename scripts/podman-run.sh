#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
IMAGE="${WINAMPSHARP_IMAGE:-winampsharp-dev:local}"

if ! command -v podman >/dev/null 2>&1; then
    echo "Erreur : Podman est requis mais n'est pas installé." >&2
    exit 127
fi

if [[ ! -x "${ROOT}/build/winampsharp" ]]; then
    echo "Erreur : lancez d'abord scripts/podman-build.sh." >&2
    exit 1
fi

if [[ -z "${DISPLAY:-}" ]]; then
    echo "Erreur : ce lanceur attend une session X11 ou XWayland (DISPLAY)." >&2
    exit 1
fi

RUNTIME_PARENT="${XDG_RUNTIME_DIR:-${TMPDIR:-/tmp}}"
RUNTIME_HOST="$(mktemp -d "${RUNTIME_PARENT}/winampsharp-runtime.XXXXXXXX")"
trap 'rm -rf -- "${RUNTIME_HOST}"' EXIT

RUN=(
    podman run --rm --userns=keep-id --network=host
    --security-opt label=disable
    --env DISPLAY
    --env XDG_RUNTIME_DIR=/run/user/1000
    --env XAUTHORITY=/tmp/winampsharp-xauthority
    --env PULSE_SERVER=unix:/run/pulse/native
    --volume "${ROOT}:/src"
    --volume "${RUNTIME_HOST}:/run/user/1000"
    --volume /tmp/.X11-unix:/tmp/.X11-unix
    --workdir /src
)

if [[ -n "${XAUTHORITY:-}" && -f "${XAUTHORITY}" ]]; then
    RUN+=(--volume "${XAUTHORITY}:/tmp/winampsharp-xauthority:ro")
elif [[ -f "${HOME}/.Xauthority" ]]; then
    RUN+=(--volume "${HOME}/.Xauthority:/tmp/winampsharp-xauthority:ro")
fi

if [[ -n "${XDG_RUNTIME_DIR:-}" && -S "${XDG_RUNTIME_DIR}/pulse/native" ]]; then
    RUN+=(--volume "${XDG_RUNTIME_DIR}/pulse/native:/run/pulse/native")
fi

if [[ -d /dev/snd ]]; then
    RUN+=(--device /dev/snd)
fi

"${RUN[@]}" "${IMAGE}" /src/build/winampsharp "$@"
