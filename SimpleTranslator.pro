QT       += core gui widgets network
CONFIG   += c++14
TARGET    = SimpleTranslator
TEMPLATE  = app

INCLUDEPATH += src/app \
               src/ui \
               src/core \
               src/platform \
               src/features/selection \
               src/features/capture

SOURCES += src/app/main.cpp \
           src/ui/mainwindow.cpp \
           src/core/translator.cpp \
           src/platform/winhook.cpp \
           src/features/selection/selectionpopup.cpp \
           src/features/capture/screenshotwidget.cpp \
           src/features/capture/capturecontroller.cpp

HEADERS += src/ui/mainwindow.h \
           src/core/translator.h \
           src/platform/winhook.h \
           src/features/selection/selectionpopup.h \
           src/features/capture/screenshotwidget.h \
           src/features/capture/capturecontroller.h

win32 {
    LIBS += -luser32
    DEFINES += NOMINMAX
}
win32-msvc* {
    QMAKE_CXXFLAGS += /utf-8
}
