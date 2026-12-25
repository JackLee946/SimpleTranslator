#pragma once
#include <QObject>
#include <QImage>

class HotkeyFilter;
class QMenu;
class QSystemTrayIcon;
class QWidget;
class QProcess;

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
    void startOcr(const QImage &image);

signals:
    void ocrFinished(const QString &text);
    void ocrFailed(const QString &error);

private:
    QWidget *m_main = nullptr;
    bool     m_capturing = false;
    bool     m_restoreMain = false;
    QProcess *m_ocrProcess = nullptr;
};
