#pragma once
#include <QAbstractNativeEventFilter>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>

class QMimeData;

namespace WinUtil {
// 当前前台窗口是否属于本进程(用来忽略在自己窗口里的选词)
bool foregroundIsSelf();
}

// 全局鼠标钩子:检测"拖选 / 双击"完成的时刻
class MouseHook : public QObject
{
    Q_OBJECT
public:
    explicit MouseHook(QObject *parent = nullptr);
    ~MouseHook() override;

    bool install();
    void uninstall();

    // 由钩子回调调用(在 GUI 线程),请保持轻量
    void handle(quint64 msg, int x, int y, quint32 time);

signals:
    void pressed();            // 任意位置左键按下
    void selectionGesture();   // 拖选结束或双击

private:
    void *m_hook = nullptr;
    int m_downX = 0, m_downY = 0, m_lastUpX = 0, m_lastUpY = 0;
    quint32 m_lastUpTime = 0;
};

// 全局热键(RegisterHotKey)
class HotkeyFilter : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
public:
    explicit HotkeyFilter(QObject *parent = nullptr);
    ~HotkeyFilter() override;

    bool registerHotkey(int id, Qt::KeyboardModifiers mods, int vk);
    void unregisterAll();

    bool nativeEventFilter(const QByteArray &eventType, void *message, long *result) override;

signals:
    void hotkeyPressed(int id);

private:
    QList<int> m_ids;
};

// 取词:模拟 Ctrl+C 读取选中文本,然后恢复原剪贴板
class SelectionGrabber : public QObject
{
    Q_OBJECT
public:
    explicit SelectionGrabber(QObject *parent = nullptr);
    ~SelectionGrabber() override;

    void grab();   // 异步,结果通过 grabbed() 返回(没取到则为空串)

signals:
    void grabbed(const QString &text);

private:
    enum State { Idle, WaitRelease, WaitCopy, Finishing };
    void tick();
    void finish(bool ok);
    void saveClipboard();
    void restoreClipboard();

    State       m_state = Idle;
    int         m_tries = 0;
    quint32     m_seq   = 0;
    QMimeData  *m_saved = nullptr;
    QTimer      m_timer;
};
