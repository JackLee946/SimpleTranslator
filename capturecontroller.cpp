#include "capturecontroller.h"

#include "screenshotwidget.h"
#include "winhook.h"

#include <QMenu>
#include <QSystemTrayIcon>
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
        connect(w, &ScreenshotWidget::finished, this, [this] {
            m_capturing = false;
            if (m_restoreMain) m_main->show();
        });
        w->start();
    });
}
