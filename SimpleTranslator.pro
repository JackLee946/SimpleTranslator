QT       += core gui widgets network
CONFIG   += c++14
TARGET    = SimpleTranslator
TEMPLATE  = app

CTRANSLATE2_ROOT = $$(CTRANSLATE2_ROOT)
SENTENCEPIECE_ROOT = $$(SENTENCEPIECE_ROOT)
RAPIDOCR_ROOT = $$(RAPIDOCR_ROOT)
!isEmpty(CTRANSLATE2_ROOT):!isEmpty(SENTENCEPIECE_ROOT) {
    QT += concurrent
    CONFIG -= c++14
    CONFIG += c++17
    DEFINES += SIMPLETRANSLATOR_WITH_CTRANSLATE2
    INCLUDEPATH += $$CTRANSLATE2_ROOT/include $$SENTENCEPIECE_ROOT/include
    LIBS += -L$$CTRANSLATE2_ROOT/lib -lctranslate2 \
            -L$$SENTENCEPIECE_ROOT/lib -lsentencepiece
}

!isEmpty(RAPIDOCR_ROOT) {
    QT += concurrent
    DEFINES += SIMPLETRANSLATOR_WITH_RAPIDOCR
    INCLUDEPATH += $$RAPIDOCR_ROOT/include
    LIBS += -L$$RAPIDOCR_ROOT/lib -lRapidOcrOnnx
}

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
           src/features/capture/capturecontroller.cpp \
           src/features/capture/ocrengine.cpp

HEADERS += src/ui/mainwindow.h \
           src/core/translator.h \
           src/platform/winhook.h \
           src/features/selection/selectionpopup.h \
           src/features/capture/screenshotwidget.h \
           src/features/capture/capturecontroller.h \
           src/features/capture/ocrengine.h

win32 {
    LIBS += -luser32
    DEFINES += NOMINMAX
}
win32-msvc* {
    QMAKE_CXXFLAGS += /utf-8
}
