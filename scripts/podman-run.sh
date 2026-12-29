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
    --env WINAMPSHARP_SETTINGS_DIR=/src/build
    --volume "${ROOT}:/src"
    --volume "${RUNTIME_HOST}:/run/user/1000"
    --volume /tmp/.X11-unix:/tmp/.X11-unix
    --workdir /src
)

HOST_DIRECTORY_INPUT="${WINAMPSHARP_HOST_DIRECTORY:-${HOME}}"
if [[ ! -d "${HOST_DIRECTORY_INPUT}" ]]; then
    echo "Erreur : le dossier hôte '${HOST_DIRECTORY_INPUT}' n'existe pas." >&2
    exit 1
fi
HOST_DIRECTORY="$(realpath "${HOST_DIRECTORY_INPUT}")"
if [[ "${HOST_DIRECTORY}" == "/" || "${HOST_DIRECTORY}" == "/src" ]]; then
    echo "Erreur : ce dossier hôte ne peut pas être monté dans le conteneur." >&2
    exit 1
fi

HOST_WRITE=0
HOST_MODE=ro
if [[ "${WINAMPSHARP_ALLOW_HOST_WRITE:-0}" == "1" ]]; then
    HOST_WRITE=1
    HOST_MODE=rw
fi
RUN+=(--volume "${HOST_DIRECTORY}:${HOST_DIRECTORY}:${HOST_MODE}"
      --env WINAMPSHARP_HOST_DIRECTORY="${HOST_DIRECTORY}"
      --env WINAMPSHARP_ALLOW_HOST_WRITE="${HOST_WRITE}")

YOUTUBE_COOKIE_INPUT="${WINAMPSHARP_YOUTUBE_COOKIES:-}"
if [[ -z "${YOUTUBE_COOKIE_INPUT}" && -f "${ROOT}/build/youtube-cookies.txt" ]]; then
    YOUTUBE_COOKIE_INPUT="${ROOT}/build/youtube-cookies.txt"
fi
if [[ -z "${YOUTUBE_COOKIE_INPUT}" && -f "${ROOT}/youtube-cookies.txt" ]]; then
    YOUTUBE_COOKIE_INPUT="${ROOT}/youtube-cookies.txt"
fi

if [[ -n "${YOUTUBE_COOKIE_INPUT}" ]]; then
    if [[ ! -f "${YOUTUBE_COOKIE_INPUT}" ]]; then
        echo "Erreur : le fichier de cookies YouTube est introuvable." >&2
        exit 1
    fi
    YOUTUBE_COOKIE_FILE="$(realpath "${YOUTUBE_COOKIE_INPUT}")"
    install -m 600 "${YOUTUBE_COOKIE_FILE}" "${RUNTIME_HOST}/youtube-cookies.txt"
    RUN+=(--env WINAMPSHARP_YOUTUBE_COOKIES=/run/user/1000/youtube-cookies.txt)
fi

if [[ -n "${WINAMPSHARP_YTDLP_BINARY:-}" ]]; then
    RUN+=(--env WINAMPSHARP_YTDLP_BINARY="${WINAMPSHARP_YTDLP_BINARY}")
fi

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
