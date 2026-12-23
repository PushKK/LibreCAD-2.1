TARGET = fontviewer
TEMPLATE = lib
CONFIG += plugin
QT += widgets

HEADERS += fontviewer.h
SOURCES += fontviewer.cpp

INCLUDEPATH += ../../librecad/src/plugins
DEPENDPATH += ../../librecad/src/plugins

CONFIG += link_pkgconfig
PKGCONFIG += freetype2

win32 {
    DESTDIR = ../../windows/resources/plugins/fontviewer
    QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
} else {
    DESTDIR = ../../unix/resources/plugins/fontviewer
}
