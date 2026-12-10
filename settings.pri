
unix {
    macx {
        INSTALLDIR = ../../
    } else {
        INSTALLDIR = ../../unix
    }
}

win32 {
    INSTALLDIR = ../../windows
    DEFINES -= UNICODE _UNICODE
}
