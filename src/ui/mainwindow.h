#pragma once
#include <QPoint>
#include <QWidget>

#include "translator.h"

class QAction;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSystemTrayIcon;
class QTimer;

class CaptureController;
class HotkeyFilter;
class MouseHook;
class ResultPopup;
class SelectionGrabber;
class TriggerButton;

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void showFromTray();

protected:
    void closeEvent(QCloseEvent *e) override;

private slots:
    // 主窗口翻译
    void translate();
    void swapLanguages();
    void onMainFinished(int id, const QString &result, const QString &detected);
    void onMainFailed(int id, const QString &error);

    // 划词翻译
    void onSelectionGesture();
    void onMousePressed();
    void onHotkey(int id);
    void startGrab(const QPoint &anchor);
    void onGrabbed(const QString &text);
    void onSelFinished(int id, const QString &result, const QString &detected);
    void onSelFailed(int id, const QString &error);

private:
    QString langCode(const QComboBox *box) const;
    void createTray();
    void loadSettings();
    void saveSettings();

    // UI
    QComboBox      *m_srcLang = nullptr;
    QComboBox      *m_dstLang = nullptr;
    QComboBox      *m_engine  = nullptr;
    QLineEdit      *m_nllbModelPath = nullptr;
    QCheckBox      *m_auto    = nullptr;
    QPlainTextEdit *m_src     = nullptr;
    QPlainTextEdit *m_dst     = nullptr;
    QPushButton    *m_btnTr   = nullptr;
    QLabel         *m_status  = nullptr;
    QTimer         *m_timer   = nullptr;

    // 托盘
    QSystemTrayIcon *m_tray   = nullptr;
    QAction         *m_actSel = nullptr;
    bool             m_tipShown = false;

    // 翻译
    Translator *m_tr    = nullptr;   // 主窗口用
    Translator *m_selTr = nullptr;   // 划词用
    int         m_mainId = 0;
    int         m_selId  = 0;
    QString     m_detected;
    QString     m_selTarget;

    // 划词
    MouseHook        *m_hook    = nullptr;
    HotkeyFilter     *m_hotkeys = nullptr;
    SelectionGrabber *m_grabber = nullptr;
    TriggerButton    *m_trigger = nullptr;
    ResultPopup      *m_popup   = nullptr;
    QPoint            m_anchor;
    CaptureController *m_capture = nullptr;
};
