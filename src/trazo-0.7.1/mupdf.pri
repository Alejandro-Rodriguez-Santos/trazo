TRAZO_MUPDF_MODE = $$(TRAZO_MUPDF)
!equals(TRAZO_MUPDF_MODE, system):exists($$PWD/runtime/include/mupdf/fitz.h) {
    INCLUDEPATH += $$PWD/runtime/include
    LIBS += -L$$PWD/runtime/lib -lmupdf
    QMAKE_LFLAGS += -Wl,-rpath-link,$$PWD/runtime/lib
} else {
    CONFIG += link_pkgconfig
    PKGCONFIG += mupdf
}
