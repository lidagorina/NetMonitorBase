#!/usr/bin/env bash
# Release-сборка NetMonitor для macOS и Linux.
# macOS: dist/macos/NetMonitor.app      Linux: dist/linux/NetMonitor/bin/NetMonitor
set -euo pipefail
cd "$(dirname "$0")"

if [[ "$(uname)" == "Darwin" ]]; then
    PLATFORM=macos
    QT_PATH="$(brew --prefix)"   # /opt/homebrew — оттуда Qt находился и раньше
else
    PLATFORM=linux
    QT_PATH="${QT_DIR:-}"      # если Qt не системный: QT_DIR=~/Qt/6.8.3/gcc_64 ./build-release.sh
fi

rm -rf "build-release-$PLATFORM" "dist/$PLATFORM"
cmake -S . -B "build-release-$PLATFORM" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PATH"
cmake --build "build-release-$PLATFORM" --parallel
cmake --install "build-release-$PLATFORM" --prefix "dist/$PLATFORM"

if [[ "$PLATFORM" == "macos" ]]; then
    APP=dist/macos/NetMonitor.app
    # Копируем в .app библиотеки Qt и плагины (в т.ч. драйвер PostgreSQL).
    # -libpath: в Homebrew части Qt лежат в разных пакетах, общая папка — /opt/homebrew/lib
    # Шум про подпись и ненужные плагины из вывода убираем — подписываем сами ниже
    "$(brew --prefix)/bin/macdeployqt" "$APP" -libpath="$(brew --prefix)/lib" -always-overwrite 2>&1 \
        | grep -vE "rpath|using QList|odesign|signature|detritus|no resources|not an object file|App store" || true

    # Плагины, которые программе не нужны (PDF, SVG, WebP, виртуальная клавиатура):
    # их библиотеки лежат в других пакетах Homebrew и в .app не попадают
    rm -f "$APP"/Contents/PlugIns/imageformats/libq{pdf,svg,webp}.dylib \
          "$APP"/Contents/PlugIns/iconengines/libqsvgicon.dylib \
          "$APP"/Contents/PlugIns/platforminputcontexts/libqtvirtualkeyboardplugin.dylib

    # libbrotlicommon нужна шрифтам Qt, но macdeployqt её не копирует
    cp -f "$(brew --prefix brotli)/lib/libbrotlicommon.1.dylib" "$APP/Contents/Frameworks/"
    chmod u+w "$APP/Contents/Frameworks/libbrotlicommon.1.dylib"

    # Проверка: все библиотеки вида @rpath/... должны лежать в Contents/Frameworks
    MISSING=$(find "$APP/Contents" -type f \( -name '*.dylib' -o -perm -u+x \) -print0 \
        | xargs -0 otool -L 2>/dev/null | awk '$1 ~ /^@rpath\// {sub("@rpath/", "", $1); print $1}' | sort -u \
        | while read -r lib; do [[ -e "$APP/Contents/Frameworks/$lib" ]] || echo "  $lib"; done)
    if [[ -n "$MISSING" ]]; then
        echo "ОШИБКА: в приложении не хватает библиотек:" >&2
        echo "$MISSING" >&2
        exit 1
    fi
    if [[ ! -e "$APP/Contents/PlugIns/sqldrivers/libqsqlpsql.dylib" ]]; then
        echo "ОШИБКА: в приложение не попал драйвер PostgreSQL (brew install qt-postgresql)" >&2
        exit 1
    fi
    xattr -cr "$APP"                                  # убираем служебные атрибуты Finder, иначе подпись не проходит
    codesign --force --deep --sign - "$APP"           # подпись для запуска на Apple Silicon
    echo "Готово: $APP"
else
    echo "Готово: dist/linux/bin/NetMonitor"
fi
