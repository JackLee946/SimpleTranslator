#include "capturecontroller.h"

#include "ocrengine.h"
#include "screenshotwidget.h"
#include "winhook.h"

#include <QMenu>
#include <QDir>
#include <QCoreApplication>
#ifdef SIMPLETRANSLATOR_WITH_RAPIDOCR
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#endif
#include <QSystemTrayIcon>
#include <QTimer>
#include <QWidget>

// 想改截图热键就改这里(QQ 默认 Ctrl+Alt+A、微信默认 Alt+A,所以用 Ctrl+Alt+S)
#define CAPTURE_HOTKEY_TEXT "Ctrl+Alt+S"

CaptureController::CaptureController(QWidget *mainWindow)
    : QObject(mainWindow), m_main(mainWindow)
{
}

void CaptureController::addToMenu(QMenu *menu)
{
    menu->addAction(QStringLiteral("截图 (" CAPTURE_HOTKEY_TEXT ")"), this, &CaptureController::start);
}

void CaptureController::registerHotkey(HotkeyFilter *hotkeys, QSystemTrayIcon *tray)
{
    if (!hotkeys->registerHotkey(kHotkeyId, Qt::ControlModifier | Qt::AltModifier, 'S')) {
        tray->showMessage(QStringLiteral("简易翻译器"),
                          QStringLiteral("截图热键 " CAPTURE_HOTKEY_TEXT " 注册失败(可能被其他程序占用),可用按钮或托盘菜单截图"),
                          QSystemTrayIcon::Warning, 5000);
    }
}

void CaptureController::start()
{
    if (m_capturing) return;
    m_capturing = true;
    m_restoreMain = m_main->isVisible();
    if (m_restoreMain) m_main->hide();           // 先隐藏主窗口,避免截到自己

    QTimer::singleShot(m_restoreMain ? 250 : 60, this, [this] {
        auto *w = new ScreenshotWidget;          // WA_DeleteOnClose
        connect(w, &ScreenshotWidget::ocrRequested, this, &CaptureController::startOcr);
        connect(w, &ScreenshotWidget::finished, this, [this] {
            m_capturing = false;
            if (m_restoreMain) m_main->show();
        });
        w->start();
    });
}

void CaptureController::startOcr(const QImage &image)
{
    if (m_ocrRunning) {
        emit ocrFailed(QStringLiteral("已有 OCR 任务正在执行"));
        return;
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    QString modelPath = QDir(appDir).filePath(QStringLiteral("models/rapidocr-ppocrv4"));
    if (!QDir(modelPath).exists())
        modelPath = QDir::cleanPath(appDir + QStringLiteral("/../models/rapidocr-ppocrv4"));
    if (!QDir(modelPath).exists()) {
        emit ocrFailed(QStringLiteral("找不到 OCR 模型，请先运行 scripts\\windows\\prepare_ocr.bat"));
        return;
    }

#ifdef SIMPLETRANSLATOR_WITH_RAPIDOCR
    m_ocrRunning = true;
    auto *watcher = new QFutureWatcher<OcrEngine::Result>(this);
    connect(watcher, &QFutureWatcher<OcrEngine::Result>::finished, this, [this, watcher] {
        const OcrEngine::Result result = watcher->result();
        watcher->deleteLater();
        m_ocrRunning = false;
        if (result.error.isEmpty())
            emit ocrFinished(result.text);
        else
            emit ocrFailed(result.error);
    });
    watcher->setFuture(QtConcurrent::run([image, modelPath] {
        return OcrEngine::recognize(image, modelPath);
    }));
#else
    Q_UNUSED(image);
    emit ocrFailed(QStringLiteral("此版本未链接 RapidOcrOnnx，请使用 scripts\\windows\\build.bat 构建"));
#endif
}
