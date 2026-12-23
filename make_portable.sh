#!/bin/bash
set -e

PROJECT_DIR="$(cd "$(dirname "$0")" && pwd)"
UNIX_DIR="$PROJECT_DIR/unix"


APP_VERSION=$(git -C "$PROJECT_DIR" describe --tags --always 2>/dev/null | sed -E 's/^v//; s/[-_].*$//')
APP_VERSION=${APP_VERSION:-2.1.4}
PKG_NAME="LibreCAD-${APP_VERSION}-Portable-Linux-$(uname -m)"
DIST_DIR="$PROJECT_DIR/dist/$PKG_NAME"

echo "=== 1. Подготовка каталогов для $PKG_NAME ==="
rm -rf "$DIST_DIR"
mkdir -p "$DIST_DIR/bin/plugins" "$DIST_DIR/lib" "$DIST_DIR/qtplugins" "$DIST_DIR/config"

# Определяем имя бинарника (librecad или librecad-custom)
BIN_SRC="$UNIX_DIR/librecad"
if [ -f "$UNIX_DIR/librecad-custom" ]; then
    BIN_SRC="$UNIX_DIR/librecad-custom"
fi

if [ ! -f "$BIN_SRC" ]; then
    echo "Ошибка: исполняемый файл не найден в $UNIX_DIR. Сначала запусти ./build.sh"
    exit 1
fi

echo "=== 2. Копирование бинарника, плагинов и ресурсов ==="
cp "$BIN_SRC" "$DIST_DIR/bin/librecad"
chmod +x "$DIST_DIR/bin/librecad"

cat << 'EOF' > "$DIST_DIR/bin/qt.conf"
[Paths]
Prefix = ..
Plugins = qtplugins
Libraries = lib
EOF

if [ -d "$UNIX_DIR/resources/plugins" ]; then
    cp -a "$UNIX_DIR/resources/plugins/"*.so "$DIST_DIR/bin/plugins/" 2>/dev/null || true
fi

cp -a "$UNIX_DIR/resources" "$DIST_DIR/bin/resources"
# Убираем дубль plugins внутри resources, так как они лежат в bin/plugins
rm -rf "$DIST_DIR/bin/resources/plugins"

cp -a "$UNIX_DIR/appdata" "$DIST_DIR/bin/appdata"

echo "=== 3. Копирование Qt5 плагинов (platforms, imageformats, iconengines) ==="
QT_PLUGINS_DIR=$(qmake -query QT_INSTALL_PLUGINS 2>/dev/null || echo "/usr/lib/x86_64-linux-gnu/qt5/plugins")
for sub in platforms imageformats iconengines xcbglintegrations; do
    if [ -d "$QT_PLUGINS_DIR/$sub" ]; then
        mkdir -p "$DIST_DIR/qtplugins/$sub"
        cp -a "$QT_PLUGINS_DIR/$sub/"*.so "$DIST_DIR/qtplugins/$sub/" 2>/dev/null || true
    fi
done

echo "=== 4. Сбор разделяемых библиотек (.so) через ldd ==="
# Исключаем только базовую libxcb.so* (с точкой!), оставляя libxcb-icccm, libxcb-keysyms и др.
EXCLUDE_REGEX="^(libc\.|libm\.|libdl\.|librt\.|libpthread\.|libgcc_s\.|libstdc\+\+\.|ld-linux|libGL\.|libGLX\.|libGLdispatch\.|libEGL\.|libX11\.|libX11-xcb\.|libxcb\.|libdrm\.|libwayland-client\.|libwayland-cursor\.|libwayland-egl\.|libwayland-server\.|libfontconfig\.|libfreetype\.|libglib-2\.0\.|libgobject-2\.0\.|libdbus-1\.|libexpat\.|libz\.|libuuid\.)"

collect_libs() {
    local target="$1"
    ldd "$target" 2>/dev/null | awk '/=> \// {print $3}' | while read -r lib; do
        base=$(basename "$lib")
        if ! echo "$base" | grep -Eq "$EXCLUDE_REGEX"; then
            if [ ! -f "$DIST_DIR/lib/$base" ] && [ -f "$lib" ]; then
                cp -L "$lib" "$DIST_DIR/lib/$base"
            fi
        fi
    done
}

collect_libs "$DIST_DIR/bin/librecad"
for so in "$DIST_DIR/bin/plugins/"*.so "$DIST_DIR/qtplugins/"*/*.so; do
    [ -f "$so" ] && collect_libs "$so"
done

# Второй проход: собираем транзитивные зависимости уже скопированных библиотек (например, libxcb-util)
for so in "$DIST_DIR/lib/"*.so*; do
    [ -f "$so" ] && collect_libs "$so"
done

echo "=== 5. Создание стартового скрипта LibreCAD-Portable.sh ==="
cat << 'EOF' > "$DIST_DIR/LibreCAD-Portable.sh"
#!/bin/bash
APP_ROOT="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"

export LD_LIBRARY_PATH="$APP_ROOT/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$APP_ROOT/qtplugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$APP_ROOT/qtplugins/platforms"

# Изолируем настройки программы внутри папки config/ рядом с приложением
export XDG_CONFIG_HOME="$APP_ROOT/config"
mkdir -p "$XDG_CONFIG_HOME"

unset QT_QPA_PLATFORMTHEME
exec "$APP_ROOT/bin/librecad" "$@"
EOF
chmod +x "$DIST_DIR/LibreCAD-Portable.sh"

echo "=== 6. Упаковка в архив .tar.gz ==="
cd "$PROJECT_DIR/dist"
tar -czf "${PKG_NAME}.tar.gz" "$PKG_NAME"

echo "Готово! Архив создан: $PROJECT_DIR/dist/${PKG_NAME}.tar.gz"
