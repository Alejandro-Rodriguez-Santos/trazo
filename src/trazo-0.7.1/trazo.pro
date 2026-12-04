QT += core gui qml quick quickcontrols2 dbus concurrent
CONFIG += c++17 release link_pkgconfig
include(mupdf.pri)
VERSION = $$cat($$PWD/VERSION, lines)
DEFINES += TRAZO_VERSION=\\\"$$VERSION\\\"
TARGET = trazo
TEMPLATE = app
HEADERS += src/backend.h src/pdfcanvas.h src/filepicker.h src/theme.h src/translator.h
SOURCES += src/main.cpp src/backend.cpp src/pdfcanvas.cpp src/filepicker.cpp src/theme.cpp src/translator.cpp
RESOURCES += src/resources.qrc

SOURCES += src/editorfeatures.cpp src/readerfeatures.cpp src/figuregeometry.cpp
SOURCES += src/queryhistory.cpp
HEADERS += src/figuregeometry.h

QT += network
SOURCES += src/instancebridge.cpp
HEADERS += src/instancebridge.h

SOURCES += src/pdfraster.cpp
HEADERS += src/pdfraster.h

SOURCES += src/trackpadinput.cpp
HEADERS += src/trackpadinput.h

QT += svg
SOURCES += src/querymath.cpp

SOURCES += src/queryai.cpp
HEADERS += src/queryai.h
