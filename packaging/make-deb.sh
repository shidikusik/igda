#!/bin/sh
# Сборка deb-пакета nebula-desktop — установка рабочей среды Nebula
# на уже существующую систему Debian/Ubuntu:
#
#   ./packaging/make-deb.sh
#   sudo apt install ./dist/nebula-desktop_1.0.0_amd64.deb
#
# Требуются: gcc, make, libx11-dev, dpkg-deb.

set -e

VERSION="1.0.0"
ARCH="amd64"
REPO_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
STAGE=$(mktemp -d)
DIST_DIR="$REPO_DIR/dist"

trap 'rm -rf "$STAGE"' EXIT

make -C "$REPO_DIR" clean install DESTDIR="$STAGE" PREFIX=/usr

mkdir -p "$STAGE/DEBIAN"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: nebula-desktop
Version: $VERSION
Section: x11
Priority: optional
Architecture: $ARCH
Depends: python3, python3-gi, python3-gi-cairo, python3-xlib, gir1.2-gtk-3.0, gir1.2-vte-2.91, gir1.2-gdkpixbuf-2.0, feh, x11-xserver-utils, adwaita-icon-theme, libx11-6
Recommends: gir1.2-gtksource-4, network-manager-gnome, fonts-dejavu
Maintainer: IGDA Project <igda@example.org>
Homepage: https://github.com/shidikusik/igda
Description: Nebula Desktop - рабочая среда Nebula OS
 Собственная рабочая среда Nebula OS: оконный менеджер nebula-wm,
 панель, меню приложений, настройки, а также набор приложений -
 файловый менеджер, текстовый редактор, терминал, калькулятор
 и просмотрщик изображений.
EOF

mkdir -p "$DIST_DIR"
dpkg-deb --build --root-owner-group "$STAGE" \
    "$DIST_DIR/nebula-desktop_${VERSION}_${ARCH}.deb"

echo "Готово: dist/nebula-desktop_${VERSION}_${ARCH}.deb"
