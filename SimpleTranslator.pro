QT       += core gui widgets network
CONFIG   += c++14
TARGET    = SimpleTranslator
TEMPLATE  = app

SOURCES += main.cpp \
           mainwindow.cpp \
           translator.cpp \
           winhook.cpp \
           selectionpopup.cpp \
           screenshotwidget.cpp \
           capturecontroller.cpp

HEADERS += mainwindow.h \
           translator.h \
           winhook.h \
           selectionpopup.h \
           screenshotwidget.h \
           capturecontroller.h

win32 {
    LIBS += -luser32
    DEFINES += NOMINMAX
}
win32-msvc* {
    QMAKE_CXXFLAGS += /utf-8
}
