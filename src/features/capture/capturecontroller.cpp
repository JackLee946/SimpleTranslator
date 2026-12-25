#include "capturecontroller.h"

#include "screenshotwidget.h"
#include "winhook.h"

#include <QMenu>
#include <QDir>
#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QSystemTrayIcon>
#include <QTemporaryFile>
#include <QTimer>
#include <QWidget>

// 想改截图热键就改这里(微信默认是 Alt+A,会冲突,所以用 Ctrl+Alt+A)
#define CAPTURE_HOTKEY_TEXT "Ctrl+Alt+A"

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
    if (!hotkeys->registerHotkey(kHotkeyId, Qt::ControlModifier | Qt::AltModifier, 'A')) {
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
    if (m_ocrProcess) {
        emit ocrFailed(QStringLiteral("已有 OCR 任务正在执行"));
        return;
    }

    auto *temp = new QTemporaryFile(this);
    temp->setFileTemplate(QDir::temp().filePath(QStringLiteral("simpletranslator-ocr-XXXXXX.png")));
    if (!temp->open()) {
        delete temp;
        emit ocrFailed(QStringLiteral("无法创建 OCR 临时图片"));
        return;
    }
    temp->close();
    const QString tempPath = temp->fileName();
    if (!image.save(tempPath, "PNG")) {
        temp->remove();
        delete temp;
        emit ocrFailed(QStringLiteral("无法保存截图用于识别"));
        return;
    }

    QString scriptPath = QDir(QCoreApplication::applicationDirPath())
                             .filePath(QStringLiteral("scripts/windows/ocr.ps1"));
    if (!QFile::exists(scriptPath)) {
        scriptPath = QDir::cleanPath(
            QCoreApplication::applicationDirPath()
            + QStringLiteral("/../../scripts/windows/ocr.ps1"));
    }
    if (!QFile::exists(scriptPath)) {
        temp->remove();
        delete temp;
        emit ocrFailed(QStringLiteral("找不到 OCR 脚本，请重新安装应用"));
        return;
    }

    m_ocrProcess = new QProcess(this);
    m_ocrProcess->setProperty("ocrOutput", QByteArray());
    connect(m_ocrProcess, &QProcess::readyReadStandardOutput, this, [this] {
        QByteArray output = m_ocrProcess->property("ocrOutput").toByteArray();
        output += m_ocrProcess->readAllStandardOutput();
        m_ocrProcess->setProperty("ocrOutput", output);
    });
    connect(m_ocrProcess, &QProcess::errorOccurred, this,
            [this, temp](QProcess::ProcessError) {
        if (!m_ocrProcess) return;
        m_ocrProcess->deleteLater();
        m_ocrProcess = nullptr;
        temp->remove();
        temp->deleteLater();
        emit ocrFailed(QStringLiteral("无法启动 Windows OCR"));
    });
    connect(m_ocrProcess, &QProcess::finished, this,
            [this, temp](int exitCode, QProcess::ExitStatus) {
        if (!m_ocrProcess) {
            temp->remove();
            temp->deleteLater();
            return;
        }
        QByteArray output = m_ocrProcess->property("ocrOutput").toByteArray();
        output += m_ocrProcess->readAllStandardOutput();
        const QString text =
            QString::fromUtf8(output).trimmed();
        const QString error =
            QString::fromUtf8(m_ocrProcess->readAllStandardError()).trimmed();
        m_ocrProcess->deleteLater();
        m_ocrProcess = nullptr;
        temp->remove();
        temp->deleteLater();
        if (exitCode == 0 && !text.isEmpty())
            emit ocrFinished(text);
        else
            emit ocrFailed(error.isEmpty()
                ? QStringLiteral("未识别到文字，请确认已安装对应 OCR 语言包")
                : error);
    });

    m_ocrProcess->start(
        QStringLiteral("powershell.exe"),
        {QStringLiteral("-NoProfile"),
         QStringLiteral("-STA"),
         QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
         QStringLiteral("-File"), scriptPath,
         QStringLiteral("-ImagePath"), tempPath});
}
