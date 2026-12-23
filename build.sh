#!/bin/bash

# Сценарий для сборки LibreCAD
# Для сборки с запуском
# $ ./build.sh run

set -e

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
#BIN_PATH="$PROJECT_DIR/unix/librecad"
BIN_PATH="$PROJECT_DIR/unix/librecad-custom"
APP_VERSION=$(git -C "$PROJECT_DIR" describe --tags --always 2>/dev/null | sed -E 's/^v//; s/[-_].*$//')
APP_VERSION=${APP_VERSION:-2.1.4}

# Определяем имя бинарника (librecad или librecad-custom)
#PORT_PATH="$PROJECT_DIR/portable/librecad"
#PORT_PATH="$PROJECT_DIR/portable/librecad-custom"
PORT_PATH="$PROJECT_DIR/dist/LibreCAD-${APP_VERSION}-Portable-Linux-$(uname -m)/LibreCAD-Portable.sh"
JOBS=$(nproc)

# Очистить после сборки
DO_CLEAN=0
# Сборка портативной версии
DO_PORT=0
# Запустить после сборки
DO_RUN=0
# Запустить как в первый раз
DO_FIRST=0
# Показать справку
DO_HELP=0

for arg in "$@"; do
    case "$arg" in
        clean) DO_CLEAN=1 ;;
        port)  DO_PORT=1 ;;
        run)   DO_RUN=1 ;;
        first) DO_FIRST=1 ;;
        help) DO_HELP=1 ;;
    esac
done

notify() {
    local title="$1"
    local text="$2"
    echo -e "\n=== $title: $text ==="
    if command -v notify-send >/dev/null 2>&1; then
        notify-send "$title" "$text" || true
    fi
}

trap 'notify "LibreCAD" "Ошибка при сборке!"' ERR

cd "$PROJECT_DIR"

if [ "$DO_HELP" -eq 1 ]; then
    echo "Помощь по командам:
clean - Очистить после сборки
port  - Сборка портативной версии
run   - Запустить сразу после сборки
first - Запустить, как в первый раз
help  - Показать справку
"
    exit
fi

if [ "$DO_CLEAN" -eq 1 ]; then
    echo "--- Полная очистка предыдущей сборки ---"
    [ -f Makefile ] && make distclean || true
    if [ -d "$PROJECT_DIR/plugins/list" ]; then
        cd "$PROJECT_DIR/plugins/list"
        [ -f Makefile ] && make distclean || true
        cd "$PROJECT_DIR"
    fi
    rm -rf "$PROJECT_DIR/generated" "$PROJECT_DIR/unix/librecad*" "$PROJECT_DIR/unix/resources/plugins"
fi

echo "--- Обновление librecad/res/icons/icons.qrc ---"
ICONS_DIR="$PROJECT_DIR/librecad/res/icons"
QRC_FILE="$ICONS_DIR/icons.qrc"

{
    echo '<!DOCTYPE RCC><RCC version="1.0">'
    echo '    <qresource prefix="/icons">'
    find "$ICONS_DIR" -maxdepth 1 -type f \( -name "*.svg" -o -name "*.png" -o -name "*.gif" -o -name "*.webp" \) -printf '        <file>%f</file>\n' | LC_ALL=C sort
    echo '    </qresource>'
    echo '</RCC>'
} > "$QRC_FILE"

echo "--- Генерация Makefile (qmake) ---"
qmake -r

echo "--- Сборка основного проекта (в $JOBS потоков) ---"
make -j"$JOBS"

if [ -d "$PROJECT_DIR/plugins/fontviewer" ]; then
    echo "--- Сборка плагина fontviewer ---"
    cd "$PROJECT_DIR/plugins/fontviewer"
    qmake
    make -j"$JOBS"
    cd "$PROJECT_DIR"
fi

if [ -d "$PROJECT_DIR/plugins/list" ]; then
    echo "--- Сборка плагина list ---"
    cd "$PROJECT_DIR/plugins/list"
    qmake
    make -j"$JOBS"
    cd "$PROJECT_DIR"
fi

echo "--- Обновление файлов переводов (.ts) ---"
if command -v lrelease >/dev/null 2>&1; then
    echo "--- Компиляция файлов переводов (.qm) прямо в папку resources/qm ---"
    mkdir -p "$PROJECT_DIR/unix/resources/qm"
    find "$PROJECT_DIR/librecad" "$PROJECT_DIR/plugins" -type f -name "*.ts" | while read -r ts; do
        base=$(basename "$ts" .ts)
        lrelease -silent "$ts" -qm "$PROJECT_DIR/unix/resources/qm/${base}.qm"
    done
fi
# Для дополнения fontviewer
if [ -d "$PROJECT_DIR/plugins/fontviewer" ]; then
    echo "--- Генерация и компиляция переводов плагина fontviewer ---"
    mkdir -p "$PROJECT_DIR/plugins/fontviewer/ts"
    mkdir -p "$PROJECT_DIR/unix/resources/plugins/fontviewer/qm"

    if command -v lupdate >/dev/null 2>&1; then
        lupdate -silent "$PROJECT_DIR/plugins/fontviewer/fontviewer.cpp" \
                -ts "$PROJECT_DIR/plugins/fontviewer/ts/fontviewer_ru.ts"
    fi

    if command -v lrelease >/dev/null 2>&1; then
        find "$PROJECT_DIR/plugins/fontviewer/ts" -type f -name "*.ts" | while read -r ts; do
            base=$(basename "$ts" .ts)
            lrelease -silent "$ts" -qm "$PROJECT_DIR/unix/resources/plugins/fontviewer/qm/${base}.qm"
        done
    fi
fi

if command -v notify-send >/dev/null 2>&1; then
    notify "LibreCAD" "Сборка закончена." || true
fi

if [ "$DO_FIRST" -eq 1 ]; then
    echo "--- Удаление папки настроек "$HOME/.config/LibreCAD" ---"

    if [ -d "$HOME/.config/LibreCAD" ]; then
        rm -rf "$HOME/.config/LibreCAD"
        echo "Каталог настроек найден и удалён"
    else
        echo "Каталог настроек не найден"
    fi

fi

RUN_PATH=""
RUN_TEXT=""
if [ "$DO_PORT" -eq 1 ]; then

    if [ "$DO_PORT" -eq 1 ]; then
        echo ""
        echo "--- Сборка портативного архива ---"
        bash "$PROJECT_DIR/make_portable.sh"
    fi

    RUN_PATH="$PORT_PATH"
    RUN_TEXT="Попытка запуска портативной версии:"
else
    RUN_PATH="$BIN_PATH"
    RUN_TEXT="Попытка запуска обычной версии:"
fi


if [ "$DO_RUN" -eq 1 ]; then

    if command -v notify-send >/dev/null 2>&1; then
        notify "LibreCAD" "$RUN_TEXT" || true
    fi

    if [ -x "$RUN_PATH" ]; then
        echo "--- LibreCAD найден: $RUN_PATH ---"
        nohup "$RUN_PATH" >/dev/null 2>&1 &
    else
        echo "Исполняемый файл не найден: $RUN_PATH"
    fi
fi
