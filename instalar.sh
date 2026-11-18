#!/bin/sh
set -eu
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
cd "$ROOT"
if [ "$(id -u)" -eq 0 ]; then
    printf 'Ejecuta este instalador como usuario normal, sin sudo. makepkg pedirá los permisos necesarios.
' >&2
    exit 1
fi
if ! command -v makepkg >/dev/null 2>&1; then
    printf 'Se necesita Arch Linux/Omarchy y base-devel. Instala: sudo pacman -Syu --needed base-devel
' >&2
    exit 1
fi
sha256sum --check SHA256SUMS
exec makepkg --syncdeps --install --cleanbuild --force "$@"
