QT += core gui qml quick quickcontrols2 dbus concurrent testlib
CONFIG += c++17 console testcase link_pkgconfig
PKGCONFIG += poppler-qt6
include(../mupdf.pri)
TARGET = trazo_tests
TEMPLATE = app
INCLUDEPATH += ../src
SOURCES += trazo_tests.cpp ../src/backend.cpp ../src/pdfcanvas.cpp ../src/filepicker.cpp ../src/theme.cpp ../src/translator.cpp
HEADERS += ../src/backend.h ../src/pdfcanvas.h ../src/filepicker.h ../src/theme.h ../src/translator.h
RESOURCES += ../src/resources.qrc

SOURCES += ../src/editorfeatures.cpp ../src/readerfeatures.cpp ../src/figuregeometry.cpp
SOURCES += ../src/queryhistory.cpp
HEADERS += ../src/figuregeometry.h

QT += network
SOURCES += ../src/instancebridge.cpp
HEADERS += ../src/instancebridge.h

SOURCES += ../src/pdfraster.cpp
HEADERS += ../src/pdfraster.h

SOURCES += ../src/trackpadinput.cpp
HEADERS += ../src/trackpadinput.h

QT += svg
SOURCES += ../src/querymath.cpp

SOURCES += ../src/queryai.cpp
HEADERS += ../src/queryai.h
