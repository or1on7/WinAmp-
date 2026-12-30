#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${1:-${ROOT}/build}"
OUT_DIR="${2:-${ROOT}/dist}"
APP_DIR="${OUT_DIR}/AppDir"
APPIMAGETOOL="${APPIMAGETOOL:-${BUILD_DIR}/tools/appimagetool-x86_64.AppImage}"

rm -rf "${APP_DIR}"
mkdir -p "${APP_DIR}/usr/bin" "${APP_DIR}/usr/lib" "${APP_DIR}/usr/tools" "${OUT_DIR}" "${BUILD_DIR}/tools"
cp "${BUILD_DIR}/winampsharp" "${APP_DIR}/usr/bin/"

copy_dependencies() {
    local binary="$1"
    local dependency base
    while IFS= read -r dependency; do
        [[ -f "${dependency}" ]] || continue
        base="${dependency##*/}"
        case "${base}" in
            linux-vdso.so*|ld-linux*.so*|libc.so.*|libpthread.so.*|libdl.so.*|librt.so.*|libm.so.*)
                continue
                ;;
        esac
        if [[ ! -f "${APP_DIR}/usr/lib/${base}" ]]; then
            cp "${dependency}" "${APP_DIR}/usr/lib/"
            copy_dependencies "${dependency}"
        fi
    done < <(ldd "${binary}" | awk '/=> \// {print $3}')
}

copy_dependencies "${BUILD_DIR}/winampsharp"

QT_PLUGIN_DIR="$(pkg-config --variable=plugindir Qt6Core 2>/dev/null || true)"
if [[ -z "${QT_PLUGIN_DIR}" || ! -d "${QT_PLUGIN_DIR}" ]]; then
    for candidate in /usr/lib/x86_64-linux-gnu/qt6/plugins /usr/lib/qt6/plugins; do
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
cp -r "${QT_PLUGIN_DIR}" "${APP_DIR}/usr/plugins"

while IFS= read -r -d '' plugin; do
    copy_dependencies "${plugin}"
done < <(find "${APP_DIR}/usr/plugins" -type f -name '*.so' -print0)

VLC_LIBDIR="$(pkg-config --variable=libdir libvlc)"
VLC_PLUGIN_DIR="${VLC_LIBDIR}/vlc/plugins"
if [[ ! -d "${VLC_PLUGIN_DIR}" ]]; then
    echo "Plugins VLC introuvables : ${VLC_PLUGIN_DIR}" >&2
    exit 1
fi
cp -r "${VLC_PLUGIN_DIR}" "${APP_DIR}/usr/vlc-plugins"

if [[ -d /etc/fonts ]]; then
    mkdir -p "${APP_DIR}/usr/etc"
    cp -r /etc/fonts "${APP_DIR}/usr/etc/"
fi

if [[ -d /usr/lib/x86_64-linux-gnu/dri ]]; then
    cp -r /usr/lib/x86_64-linux-gnu/dri "${APP_DIR}/usr/lib/"
    copy_dependencies "${APP_DIR}/usr/lib/dri/libdril_dri.so"
fi
for library in /usr/lib/x86_64-linux-gnu/libgallium-*.so \
    /usr/lib/x86_64-linux-gnu/libEGL_mesa.so.0 \
    /usr/lib/x86_64-linux-gnu/libGLX_mesa.so.0 \
    /usr/lib/x86_64-linux-gnu/libwayland-egl.so.1; do
    [[ -e "${library}" ]] || continue
    cp -L "${library}" "${APP_DIR}/usr/lib/"
    copy_dependencies "${library}"
done
if [[ -d /usr/share/glvnd/egl_vendor.d ]]; then
    mkdir -p "${APP_DIR}/usr/share/glvnd"
    cp -r /usr/share/glvnd/egl_vendor.d "${APP_DIR}/usr/share/glvnd/"
fi

fetch_checked() {
    local url="$1"
    local destination="$2"
    local expected="$3"
    curl -fL --retry 3 -o "${destination}" "${url}"
    echo "${expected}  ${destination}" | sha256sum -c -
}

fetch_checked \
    https://github.com/yt-dlp/yt-dlp/releases/download/2026.12.12/yt-dlp_linux \
    "${APP_DIR}/usr/tools/yt-dlp" \
    57fb976d662123be366065e364f0f4a8924007c2988c7b1ca3b309201333cc7a
chmod 755 "${APP_DIR}/usr/tools/yt-dlp"

fetch_checked \
    https://github.com/denoland/deno/releases/download/v2.9.10/deno-x86_64-unknown-linux-gnu.zip \
    "${OUT_DIR}/deno.zip" \
    8ce63c0f2940d01c56d01c24669876398f2308ace98791f0648e882e09cb2b63
rm -rf "${OUT_DIR}/deno"
unzip -q "${OUT_DIR}/deno.zip" -d "${OUT_DIR}/deno"
install -m 755 "${OUT_DIR}/deno/deno" "${APP_DIR}/usr/tools/deno"
rm -rf "${OUT_DIR}/deno" "${OUT_DIR}/deno.zip"

if [[ ! -f "${APPIMAGETOOL}" ]]; then
    fetch_checked \
        https://github.com/AppImage/appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
        "${APPIMAGETOOL}" \
        ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
    chmod 755 "${APPIMAGETOOL}"
fi

cat > "${APP_DIR}/AppRun" <<'EOF'
#!/bin/sh
HERE="$(dirname "$(readlink -f "$0")")"
export PATH="${HERE}/usr/tools:${HERE}/usr/bin:${PATH}"
export LD_LIBRARY_PATH="${HERE}/usr/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
export QT_PLUGIN_PATH="${HERE}/usr/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="${HERE}/usr/plugins/platforms"
export VLC_PLUGIN_PATH="${HERE}/usr/vlc-plugins"
export FONTCONFIG_PATH="${HERE}/usr/etc/fonts"
export FONTCONFIG_FILE="${HERE}/usr/etc/fonts/fonts.conf"
export LIBGL_DRIVERS_PATH="${HERE}/usr/lib/dri"
export __EGL_VENDOR_LIBRARY_FILENAMES="${HERE}/usr/share/glvnd/egl_vendor.d/50_mesa.json"
exec "${HERE}/usr/bin/winampsharp" "$@"
EOF
chmod 755 "${APP_DIR}/AppRun"

cat > "${APP_DIR}/usr/bin/qt.conf" <<'EOF'
[Paths]
Plugins = ../plugins
EOF

cp "${ROOT}/packaging/linux/winampsharp.desktop" "${APP_DIR}/"
rsvg-convert -w 256 -h 256 "${ROOT}/resources/icons/winampsharp.svg" -o "${APP_DIR}/winampsharp.png"

"${APPIMAGETOOL}" --appimage-extract-and-run --no-appstream \
    "${APP_DIR}" "${OUT_DIR}/WinAmpSharp-Linux-x86_64.AppImage"
chmod 755 "${OUT_DIR}/WinAmpSharp-Linux-x86_64.AppImage"

echo "AppImage créée : ${OUT_DIR}/WinAmpSharp-Linux-x86_64.AppImage"
