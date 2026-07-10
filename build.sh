#!/bin/sh
# Сборка загрузочного ISO Nebula OS.
#
#   ./build.sh            — сборка в Docker-контейнере debian:bookworm
#                           (подходит для любой машины с Docker)
#   sudo ./build.sh --native
#                         — прямая сборка (нужны Debian/Ubuntu, root
#                           и пакет live-build)
#
# Результат: dist/nebula-os-<версия>-amd64.iso

set -e

VERSION="1.0"
REPO_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ISO_DIR="$REPO_DIR/iso"
DIST_DIR="$REPO_DIR/dist"

copy_sources() {
    # Кладём исходники Nebula внутрь будущей файловой системы,
    # чтобы hook 0100 собрал их в chroot.
    SRC_DEST="$ISO_DIR/config/includes.chroot/usr/src/igda"
    rm -rf "$SRC_DEST"
    mkdir -p "$SRC_DEST"
    for item in Makefile de apps; do
        cp -a "$REPO_DIR/$item" "$SRC_DEST/"
    done
    rm -f "$SRC_DEST/de/wm/nebula-wm"
}

native_build() {
    if [ "$(id -u)" -ne 0 ]; then
        echo "Ошибка: прямая сборка требует root (sudo ./build.sh --native)." >&2
        exit 1
    fi
    if ! command -v lb >/dev/null 2>&1; then
        echo "Ошибка: не найден live-build. Установите: apt-get install live-build" >&2
        exit 1
    fi

    copy_sources
    cd "$ISO_DIR"
    lb clean
    lb config
    lb build

    mkdir -p "$DIST_DIR"
    ISO_FILE=$(ls live-image-*.hybrid.iso 2>/dev/null | head -n1)
    if [ -z "$ISO_FILE" ]; then
        echo "Ошибка: live-build не создал ISO-образ." >&2
        exit 1
    fi
    mv "$ISO_FILE" "$DIST_DIR/nebula-os-$VERSION-amd64.iso"
    echo
    echo "Готово: dist/nebula-os-$VERSION-amd64.iso"
    echo "Проверить в QEMU:"
    echo "  qemu-system-x86_64 -m 2048 -enable-kvm -cdrom dist/nebula-os-$VERSION-amd64.iso"
}

docker_build() {
    if ! command -v docker >/dev/null 2>&1; then
        echo "Ошибка: нет Docker. Либо установите Docker, либо на Debian/Ubuntu" >&2
        echo "запустите: sudo ./build.sh --native" >&2
        exit 1
    fi
    echo "Сборка Nebula OS в контейнере debian:bookworm..."
    docker run --rm --privileged \
        -v "$REPO_DIR:/build" \
        -w /build \
        debian:bookworm \
        sh -c "apt-get update && \
               apt-get install -y --no-install-recommends live-build ca-certificates && \
               ./build.sh --native"
}

case "${1:-}" in
    --native) native_build ;;
    "")       docker_build ;;
    *)
        echo "Использование: ./build.sh [--native]" >&2
        exit 1
        ;;
esac
