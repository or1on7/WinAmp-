#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${1:-${ROOT}/build}"
OUT_DIR="${2:-${ROOT}/dist}"
DEST="${OUT_DIR}/WinAmpSharp-Windows-x86_64"
: "${LIBVLC_ROOT:?LIBVLC_ROOT doit pointer vers le SDK VLC Windows}"

rm -rf "${DEST}"
mkdir -p "${DEST}/tools" "${DEST}/plugins" "${DEST}/vlc-plugins" "${OUT_DIR}"
cp "${BUILD_DIR}/winampsharp.exe" "${DEST}/"
if compgen -G "${BUILD_DIR}/*.dll" > /dev/null; then
    cp "${BUILD_DIR}"/*.dll "${DEST}/"
fi

copy_dependencies() {
    local binary="$1"
    local dependency base
    while IFS= read -r dependency; do
        [[ -f "${dependency}" ]] || continue
        case "${dependency}" in
            /c/Windows/*|/c/WINDOWS/*)
                continue
                ;;
        esac
        base="${dependency##*/}"
        if [[ ! -f "${DEST}/${base}" ]]; then
            cp "${dependency}" "${DEST}/"
            copy_dependencies "${dependency}"
        fi
    done < <(ldd "${binary}" | awk '/=> \// {print $3}')
}

copy_dependencies "${BUILD_DIR}/winampsharp.exe"

QT_PLUGIN_DIR="$(pkg-config --variable=plugindir Qt6Core 2>/dev/null || true)"
if [[ -z "${QT_PLUGIN_DIR}" || ! -d "${QT_PLUGIN_DIR}" ]]; then
    for candidate in /ucrt64/share/qt6/plugins /ucrt64/lib/qt6/plugins; do
        if [[ -d "${candidate}" ]]; then
            QT_PLUGIN_DIR="${candidate}"
            break
        fi
    done
fi
if [[ -z "${QT_PLUGIN_DIR}" || ! -d "${QT_PLUGIN_DIR}" ]]; then
    echo "Plugins Qt introuvables." >&2
    exit 1
fi
cp -r "${QT_PLUGIN_DIR}/." "${DEST}/plugins/"

if [[ -d "${BUILD_DIR}/plugins" ]]; then
    cp -r "${BUILD_DIR}/plugins/." "${DEST}/vlc-plugins/"
else
    cp -r "${LIBVLC_ROOT}/plugins/." "${DEST}/vlc-plugins/"
fi

fetch_checked() {
    local url="$1"
    local destination="$2"
    local expected="$3"
    curl -fL --retry 3 -o "${destination}" "${url}"
    echo "${expected}  ${destination}" | sha256sum -c -
}

fetch_checked \
    https://github.com/yt-dlp/yt-dlp/releases/download/2026.12.12/yt-dlp.exe \
    "${DEST}/tools/yt-dlp.exe" \
    4ecf269cf8d492df9a1e5c8b52658a2b531bb18cb7739045229707fa3d8c76b6

fetch_checked \
    https://github.com/denoland/deno/releases/download/v2.9.10/deno-x86_64-pc-windows-msvc.zip \
    "${OUT_DIR}/deno-windows.zip" \
    a450f28de01bcad49005eb4a1963883e871c19a0a1f642292882e5d079f3482d
rm -rf "${OUT_DIR}/deno-windows"
unzip -q "${OUT_DIR}/deno-windows.zip" -d "${OUT_DIR}/deno-windows"
install -m 755 "${OUT_DIR}/deno-windows/deno.exe" "${DEST}/tools/deno.exe"
rm -rf "${OUT_DIR}/deno-windows" "${OUT_DIR}/deno-windows.zip"

cat > "${DEST}/WinAmpSharp.bat" <<'EOF'
@echo off
set "PATH=%~dp0tools;%PATH%"
set "QT_PLUGIN_PATH=%~dp0plugins"
set "QT_QPA_PLATFORM_PLUGIN_PATH=%~dp0plugins\platforms"
set "VLC_PLUGIN_PATH=%~dp0vlc-plugins"
"%~dp0winampsharp.exe" %*
EOF

cat > "${DEST}/qt.conf" <<'EOF'
[Paths]
Plugins = plugins
EOF

cat > "${DEST}/LISEZ-MOI.txt" <<'EOF'
WinAmp# — version Windows x86_64

Lancer WinAmpSharp.bat pour démarrer le lecteur avec les plugins Qt et VLC.

Pour la lecture YouTube, définir le chemin du fichier de cookies avant le lancement :
  set WINAMPSHARP_YOUTUBE_COOKIES=C:\chemin\vers\cookies.txt
  WinAmpSharp.bat

Le fichier de cookies est personnel : ne pas le distribuer ni le committer.
yt-dlp.exe et deno.exe sont inclus dans tools/ pour la résolution des flux.
EOF

rm -f "${OUT_DIR}/WinAmpSharp-Windows-x86_64.zip"
(
    cd "${OUT_DIR}"
    7z a -tzip "WinAmpSharp-Windows-x86_64.zip" "WinAmpSharp-Windows-x86_64"
)

echo "Archive créée : ${OUT_DIR}/WinAmpSharp-Windows-x86_64.zip"
