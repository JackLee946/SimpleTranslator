#pragma once
#include <QObject>

class HotkeyFilter;
class QMenu;
class QSystemTrayIcon;
class QWidget;

// 截图功能的接入层:全局热键 Ctrl+Alt+A、托盘菜单项、主窗口按钮。
// 截图遮罩本身是 ScreenshotWidget(从 ScreenShotTool 合并过来)。
class CaptureController : public QObject
{
    Q_OBJECT
public:
    static const int kHotkeyId = 2;

    explicit CaptureController(QWidget *mainWindow);

    void addToMenu(QMenu *menu);
    void registerHotkey(HotkeyFilter *hotkeys, QSystemTrayIcon *tray);

public slots:
    void start();

private:
    QWidget *m_main = nullptr;
    bool     m_capturing = false;
    bool     m_restoreMain = false;
};
