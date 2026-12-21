#!/bin/sh

THISDIR="`pwd`"
LC_DIR="${THISDIR}/librecad"
PL_DIR="${THISDIR}/plugins"
RESOURCEDIR="${THISDIR}/unix/resources"
APPDATADIR="${THISDIR}/unix/appdata"
DESKTOPDIR="${THISDIR}/desktop"
# For Qt6
#LUPDATE="/usr/lib/qt6/bin/lupdate"
#LRELEASE="/usr/lib/qt6/bin/lrelease"
# For Qt5
LUPDATE="lupdate"
LRELEASE="lrelease"

# Create dirs for unix directory
mkdir -p -- "${RESOURCEDIR}"/docs "${RESOURCEDIR}"/fonts "${RESOURCEDIR}"/patterns "${RESOURCEDIR}"/qm

# Copy files to unix directory
echo -n "Copy docs to ${RESOURCEDIR}/docs: "
cp "${LC_DIR}"/support/doc/*.pdf "${RESOURCEDIR}"/docs
echo "Ok."

echo -n "Copy fonts to ${RESOURCEDIR}/fonts: "
cp "${LC_DIR}"/support/fonts/*.lff "${RESOURCEDIR}"/fonts 2>/dev/null || true
cp "${LC_DIR}"/support/fonts/*.ttf "${RESOURCEDIR}"/fonts 2>/dev/null || true
cp "${LC_DIR}"/support/fonts/*.otf "${RESOURCEDIR}"/fonts 2>/dev/null || true
echo "Ok."

echo -n "Copy library to ${RESOURCEDIR}/library: "
cp -r "${LC_DIR}"/support/library "${RESOURCEDIR}"
echo "Ok."

echo -n "Copy patterns to ${RESOURCEDIR}/patterns: "
cp "${LC_DIR}"/support/patterns/*.dxf "${RESOURCEDIR}"/patterns
echo "Ok."

# Update translations
echo -n "Update translations from .cpp to .ts: "
${LUPDATE} -silent librecad/ -extensions cpp,ui -ts librecad/src/ts/*.ts
${LUPDATE} -silent plugins/ -extensions cpp,ui -ts plugins/ts/*.ts
echo "Ok."

# Generate translations from .ts to /unix/resources/qm
echo -n "Generate translations from .ts to ${RESOURCEDIR}/qm/*.qm: "
${LRELEASE} -silent librecad/src/ts/*.ts
mv librecad/src/ts/*.qm ${RESOURCEDIR}/qm
${LRELEASE} -silent plugins/ts/*.ts
mv plugins/ts/*.qm ${RESOURCEDIR}/qm
echo "Ok."

# copy desktop and appdata files to unix/appdata/
echo -n "Copy desktop and appdata files to ${APPDATADIR}: "
mkdir -p "${APPDATADIR}"
cp "${DESKTOPDIR}"/librecad.desktop "${APPDATADIR}"/
cp "${DESKTOPDIR}"/librecad.appdata.xml "${APPDATADIR}"/

### --- сборка переносимой версии:
# Запуск ./scripts/postprocess-unix.sh portable ---
if [ "$1" = "portable" ]; then
    PORTABLE=portable
    rm -rf $PORTABLE
    mkdir -p $PORTABLE/lib $PORTABLE/plugins/platforms \
             $PORTABLE/plugins/imageformats $PORTABLE/resources

    # бинарник и ресурсы из уже собранной unix/
    cp unix/librecad $PORTABLE/
    cp -r unix/resources/* $PORTABLE/resources/
    cp -r "${APPDATADIR}" $PORTABLE/

    QT_LIBS=$(qmake -query QT_INSTALL_LIBS)
    QT_PLUGINS=$(qmake -query QT_INSTALL_PLUGINS)

    # 1. Все зависимости бинарника, кроме базовых системных
    ldd unix/librecad | awk '/=> \//{print $3}' | while read -r lib; do
        case "$lib" in
            */libc.so*|*/libm.so*|*/libpthread*|*/libdl*|*/ld-linux*|*/librt*|*/libnsl*) ;;
            *) cp -L "$lib" $PORTABLE/lib/ ;;
        esac
    done

    # 2. Все библиотеки Qt + XcbQpa (нужна libqxcb.so)
    cp -L $QT_LIBS/libQt5*.so* $PORTABLE/lib/ 2>/dev/null

    # 3. Плагины Qt: платформа, форматы изображений
    cp -r $QT_PLUGINS/platforms      $PORTABLE/plugins/
    cp -r $QT_PLUGINS/imageformats   $PORTABLE/plugins/
    cp -r $QT_PLUGINS/iconengines    $PORTABLE/plugins/ 2>/dev/null

    # 4. qt.conf — чтобы программа нашла плагины рядом с собой
    cat > $PORTABLE/qt.conf <<'EOF'
[Paths]
Prefix=.
Plugins=plugins
EOF

    # 5. Запускатель
    cat > $PORTABLE/librecad_run <<'EOF'
#!/bin/sh
DIR=$(dirname "$(readlink -f "$0")")
export LD_LIBRARY_PATH="$DIR/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$DIR/librecad" "$@"
EOF
    chmod +x $PORTABLE/librecad_run

    echo "Portable bundle: $PORTABLE/"
fi
