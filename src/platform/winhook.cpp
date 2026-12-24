#include "winhook.h"

#include <QApplication>
#include <QClipboard>
#include <QMimeData>

#include <windows.h>
#include <cstdlib>

// ------------------------------------------------------------------ WinUtil
bool WinUtil::foregroundIsSelf()
{
    HWND fg = GetForegroundWindow();
    if (!fg) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return pid == GetCurrentProcessId();
}

// ---------------------------------------------------------------- MouseHook
static HHOOK      g_hook = nullptr;
static MouseHook *g_inst = nullptr;

static LRESULT CALLBACK mouseProc(int code, WPARAM wp, LPARAM lp)
{
    if (code == HC_ACTION && g_inst) {
        const MSLLHOOKSTRUCT *ms = reinterpret_cast<const MSLLHOOKSTRUCT *>(lp);
        g_inst->handle(quint64(wp), ms->pt.x, ms->pt.y, quint32(ms->time));
    }
    return CallNextHookEx(g_hook, code, wp, lp);
}

MouseHook::MouseHook(QObject *parent) : QObject(parent) {}

MouseHook::~MouseHook() { uninstall(); }

bool MouseHook::install()
{
    if (g_hook) return true;
    g_inst = this;
    g_hook = SetWindowsHookExW(WH_MOUSE_LL, mouseProc, GetModuleHandleW(nullptr), 0);
    m_hook = g_hook;
    return g_hook != nullptr;
}

void MouseHook::uninstall()
{
    if (g_hook && g_inst == this) {
        UnhookWindowsHookEx(g_hook);
        g_hook = nullptr;
        g_inst = nullptr;
        m_hook = nullptr;
    }
}

void MouseHook::handle(quint64 msg, int x, int y, quint32 time)
{
    if (msg == WM_LBUTTONDOWN) {
        m_downX = x;
        m_downY = y;
        emit pressed();
    } else if (msg == WM_LBUTTONUP) {
        const int dx = x - m_downX, dy = y - m_downY;
        const bool dragged = (dx * dx + dy * dy) > 64;          // 拖动超过约 8px
        const int  ux = x - m_lastUpX, uy = y - m_lastUpY;
        const bool dbl = (time - m_lastUpTime) <= GetDoubleClickTime()
                         && (ux * ux + uy * uy) <= 16;
        m_lastUpTime = time;
        m_lastUpX = x;
        m_lastUpY = y;
        if (dragged || dbl)
            emit selectionGesture();
    }
}

// ------------------------------------------------------------- HotkeyFilter
HotkeyFilter::HotkeyFilter(QObject *parent) : QObject(parent) {}

HotkeyFilter::~HotkeyFilter() { unregisterAll(); }

bool HotkeyFilter::registerHotkey(int id, Qt::KeyboardModifiers mods, int vk)
{
    UINT m = MOD_NOREPEAT;
    if (mods & Qt::ControlModifier) m |= MOD_CONTROL;
    if (mods & Qt::AltModifier)     m |= MOD_ALT;
    if (mods & Qt::ShiftModifier)   m |= MOD_SHIFT;
    if (mods & Qt::MetaModifier)    m |= MOD_WIN;
    if (!RegisterHotKey(nullptr, id, m, UINT(vk)))
        return false;
    m_ids.append(id);
    return true;
}

void HotkeyFilter::unregisterAll()
{
    for (int id : m_ids)
        UnregisterHotKey(nullptr, id);
    m_ids.clear();
}

bool HotkeyFilter::nativeEventFilter(const QByteArray &eventType, void *message, long *result)
{
    Q_UNUSED(result);
    if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
        const MSG *msg = static_cast<const MSG *>(message);
        if (msg->message == WM_HOTKEY) {
            emit hotkeyPressed(int(msg->wParam));
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------- SelectionGrabber
static bool keyDown(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

static void sendCtrlC()
{
    INPUT in[4] = {};
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = VK_CONTROL;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = 'C';
    in[2].type = INPUT_KEYBOARD; in[2].ki.wVk = 'C';        in[2].ki.dwFlags = KEYEVENTF_KEYUP;
    in[3].type = INPUT_KEYBOARD; in[3].ki.wVk = VK_CONTROL; in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, in, sizeof(INPUT));
}

SelectionGrabber::SelectionGrabber(QObject *parent) : QObject(parent)
{
    m_timer.setInterval(15);
    connect(&m_timer, &QTimer::timeout, this, &SelectionGrabber::tick);
}

SelectionGrabber::~SelectionGrabber() { delete m_saved; }

void SelectionGrabber::grab()
{
    if (m_state != Idle) return;
    m_state = WaitRelease;
    m_tries = 0;
    m_timer.start();
}

void SelectionGrabber::tick()
{
    if (m_state == WaitRelease) {
        // 等用户松开热键(Ctrl/Alt/Shift/Win/T),否则会变成 Ctrl+Alt+C
        const bool held = keyDown(VK_CONTROL) || keyDown(VK_MENU) || keyDown(VK_SHIFT)
                          || keyDown(VK_LWIN) || keyDown(VK_RWIN) || keyDown('T');
        if (held && ++m_tries < 40) return;

        saveClipboard();
        m_seq = GetClipboardSequenceNumber();
        sendCtrlC();
        m_state = WaitCopy;
        m_tries = 0;
        return;
    }

    if (m_state == WaitCopy) {
        if (GetClipboardSequenceNumber() != m_seq) {
            m_state = Finishing;                       // 稍等片刻,让源程序写完所有格式
            QTimer::singleShot(40, this, [this] { finish(true); });
        } else if (++m_tries >= 25) {
            finish(false);                             // 约 375ms 没变化:没有选中文本
        }
    }
}

void SelectionGrabber::finish(bool ok)
{
    m_timer.stop();
    QString text;
    if (ok) {
        text = QApplication::clipboard()->text();
        restoreClipboard();
    } else {
        delete m_saved;
        m_saved = nullptr;
    }
    m_state = Idle;
    emit grabbed(text);
}

void SelectionGrabber::saveClipboard()
{
    delete m_saved;
    m_saved = nullptr;
    const QMimeData *src = QApplication::clipboard()->mimeData();
    if (!src) return;
    m_saved = new QMimeData;
    for (const QString &f : src->formats())
        m_saved->setData(f, src->data(f));
}

void SelectionGrabber::restoreClipboard()
{
    QClipboard *cb = QApplication::clipboard();
    if (m_saved && !m_saved->formats().isEmpty()) {
        cb->setMimeData(m_saved);      // 所有权转移给剪贴板
        m_saved = nullptr;
    } else {
        cb->clear();
        delete m_saved;
        m_saved = nullptr;
    }
}
