#include "mainwindow.h"

#include "capturecontroller.h"
#include "selectionpopup.h"
#include "winhook.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QCursor>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QVBoxLayout>

namespace {

struct Lang { const char *code; const char *name; };
const Lang kLangs[] = {
    {"auto",  "自动检测"},
    {"zh-CN", "中文(简体)"},
    {"zh-TW", "中文(繁體)"},
    {"en",    "English"},
    {"ja",    "日本語"},
    {"ko",    "한국어"},
    {"fr",    "Français"},
    {"de",    "Deutsch"},
    {"es",    "Español"},
    {"ru",    "Русский"},
};

QIcon makeAppIcon()
{
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#2f7df6"));
    p.drawRoundedRect(QRectF(2, 2, 60, 60), 14, 14);
    QFont f;
    f.setBold(true);
    f.setPixelSize(40);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRect(0, 0, 64, 64), Qt::AlignCenter, QStringLiteral("译"));
    p.end();
    return QIcon(pm);
}

bool hasChinese(const QString &t)
{
    for (const QChar &c : t) {
        const ushort u = c.unicode();
        if (u >= 0x4E00 && u <= 0x9FFF) return true;
    }
    return false;
}

#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
QString defaultNllbModelPath()
{
    const QString modelRelativePath =
        QStringLiteral("models/nllb-200-distilled-600M");
    QDir applicationDir(QCoreApplication::applicationDirPath());
    QString path = applicationDir.filePath(modelRelativePath);
    if (!QDir(path).exists())
        path = applicationDir.filePath(QStringLiteral("../") + modelRelativePath);
    return QDir::cleanPath(path);
}
#endif

} // namespace

MainWindow::MainWindow(QWidget *parent) : QWidget(parent)
{
    setWindowTitle(QStringLiteral("简易翻译器"));
    setWindowIcon(makeAppIcon());
    resize(820, 480);

    // ---- 顶部:语言选择 ----
    m_srcLang = new QComboBox;
    m_dstLang = new QComboBox;
    for (const Lang &l : kLangs) {
        m_srcLang->addItem(QString::fromUtf8(l.name), QString::fromLatin1(l.code));
        if (QLatin1String(l.code) != QLatin1String("auto"))
            m_dstLang->addItem(QString::fromUtf8(l.name), QString::fromLatin1(l.code));
    }
    m_dstLang->setCurrentIndex(m_dstLang->findData(QStringLiteral("en")));

    auto *btnSwap = new QPushButton(QStringLiteral("⇄"));
    btnSwap->setFixedWidth(40);
    btnSwap->setToolTip(QStringLiteral("交换语言和文本"));

    m_engine = new QComboBox;
    m_engine->addItem(QStringLiteral("Google"));
    m_engine->addItem(QStringLiteral("MyMemory"));
#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
    m_engine->addItem(QStringLiteral("NLLB-200（本地）"));

    m_nllbModelPath = new QLineEdit(defaultNllbModelPath());
    m_nllbModelPath->setFixedWidth(250);
    m_nllbModelPath->setPlaceholderText(QStringLiteral("NLLB 模型目录"));
#endif

    m_auto = new QCheckBox(QStringLiteral("输入时自动翻译"));

    auto *top = new QHBoxLayout;
    top->addWidget(m_srcLang, 1);
    top->addWidget(btnSwap);
    top->addWidget(m_dstLang, 1);
    top->addSpacing(16);
    top->addWidget(new QLabel(QStringLiteral("引擎:")));
    top->addWidget(m_engine);
#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
    top->addWidget(new QLabel(QStringLiteral("模型目录:")));
    top->addWidget(m_nllbModelPath);
#endif
    top->addWidget(m_auto);

    // ---- 中部:文本框 ----
    m_src = new QPlainTextEdit;
    m_src->setPlaceholderText(QStringLiteral("在此输入要翻译的文本…  (Ctrl+Enter 翻译)"));
    m_dst = new QPlainTextEdit;
    m_dst->setReadOnly(true);
    m_dst->setPlaceholderText(QStringLiteral("翻译结果"));
    QFont f = m_src->font();
    f.setPointSize(11);
    m_src->setFont(f);
    m_dst->setFont(f);

    auto *mid = new QHBoxLayout;
    mid->addWidget(m_src);
    mid->addWidget(m_dst);

    // ---- 底部 ----
    m_btnTr = new QPushButton(QStringLiteral("翻译"));
    m_btnTr->setDefault(true);
    auto *btnCopy  = new QPushButton(QStringLiteral("复制结果"));
    auto *btnClear = new QPushButton(QStringLiteral("清空"));
    m_status = new QLabel(QStringLiteral("就绪"));

    auto *bottom = new QHBoxLayout;
    bottom->addWidget(m_status, 1);
    bottom->addWidget(btnClear);
    bottom->addWidget(btnCopy);
    bottom->addWidget(m_btnTr);

    auto *root = new QVBoxLayout(this);
    root->addLayout(top);
    root->addLayout(mid, 1);
    root->addLayout(bottom);

    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    m_timer->setInterval(700);

    // ---- 翻译器 ----
    m_capture = new CaptureController(this);
    m_tr    = new Translator(this);
    m_selTr = new Translator(this);
#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
    connect(m_nllbModelPath, &QLineEdit::textChanged, this, [this](const QString &path) {
        m_tr->setModelPath(path);
        m_selTr->setModelPath(path);
    });
    m_tr->setModelPath(m_nllbModelPath->text());
    m_selTr->setModelPath(m_nllbModelPath->text());
#endif
    connect(m_tr, &Translator::finished, this, &MainWindow::onMainFinished);
    connect(m_tr, &Translator::failed,   this, &MainWindow::onMainFailed);
    connect(m_selTr, &Translator::finished, this, &MainWindow::onSelFinished);
    connect(m_selTr, &Translator::failed,   this, &MainWindow::onSelFailed);

    // ---- 托盘 + 设置 ----
    createTray();
    loadSettings();

    // ---- 主窗口信号 ----
    connect(m_btnTr, &QPushButton::clicked, this, &MainWindow::translate);
    connect(btnSwap, &QPushButton::clicked, this, &MainWindow::swapLanguages);
    connect(btnClear, &QPushButton::clicked, this, [this] {
        m_src->clear();
        m_dst->clear();
        m_status->setText(QStringLiteral("就绪"));
    });
    connect(btnCopy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_dst->toPlainText());
        m_status->setText(QStringLiteral("已复制到剪贴板"));
    });
    connect(m_timer, &QTimer::timeout, this, &MainWindow::translate);
    connect(m_src, &QPlainTextEdit::textChanged, this, [this] {
        if (m_auto->isChecked()) m_timer->start();
    });
    connect(m_dstLang, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        if (m_auto->isChecked() && !m_src->toPlainText().trimmed().isEmpty()) translate();
    });
    auto *sc1 = new QShortcut(QKeySequence(Qt::CTRL + Qt::Key_Return), this);
    auto *sc2 = new QShortcut(QKeySequence(Qt::CTRL + Qt::Key_Enter), this);
    connect(sc1, &QShortcut::activated, this, &MainWindow::translate);
    connect(sc2, &QShortcut::activated, this, &MainWindow::translate);

    // ---- 划词翻译 ----
    m_trigger = new TriggerButton;       // 顶层窗口,不挂父对象(否则主窗口隐藏时会跟着隐藏)
    m_popup   = new ResultPopup;
    m_grabber = new SelectionGrabber(this);
    m_hook    = new MouseHook(this);
    m_hotkeys = new HotkeyFilter(this);

    connect(m_trigger, &TriggerButton::clicked, this, [this] {
        startGrab(m_trigger->geometry().bottomLeft());
    });
    connect(m_popup, &ResultPopup::openMainRequested, this,
            [this](const QString &s, const QString &r) {
        m_src->setPlainText(s);
        m_timer->stop();                 // setPlainText 会触发自动翻译定时器,这里取消
        m_dst->setPlainText(r);
        showFromTray();
    });
    connect(m_grabber, &SelectionGrabber::grabbed, this, &MainWindow::onGrabbed);

    // 钩子回调里不能做重活,用队列连接丢回事件循环处理
    connect(m_hook, &MouseHook::selectionGesture, this, &MainWindow::onSelectionGesture,
            Qt::QueuedConnection);
    connect(m_hook, &MouseHook::pressed, this, &MainWindow::onMousePressed,
            Qt::QueuedConnection);
    m_hook->install();

    qApp->installNativeEventFilter(m_hotkeys);
    connect(m_hotkeys, &HotkeyFilter::hotkeyPressed, this, &MainWindow::onHotkey);
    m_capture->registerHotkey(m_hotkeys, m_tray);
    if (!m_hotkeys->registerHotkey(1, Qt::ControlModifier | Qt::AltModifier, 'T')) {
        m_tray->showMessage(QStringLiteral("简易翻译器"),
                            QStringLiteral("热键 Ctrl+Alt+T 注册失败(可能被其他程序占用)"),
                            QSystemTrayIcon::Warning, 5000);
    }

    connect(qApp, &QApplication::aboutToQuit, this, [this] {
        saveSettings();
        m_hook->uninstall();
        m_hotkeys->unregisterAll();
    });
}

MainWindow::~MainWindow()
{
    delete m_trigger;
    delete m_popup;
}

QString MainWindow::langCode(const QComboBox *box) const
{
    return box->currentData().toString();
}

// ---------------------------------------------------------------- 托盘
void MainWindow::createTray()
{
    m_tray = new QSystemTrayIcon(makeAppIcon(), this);
    m_tray->setToolTip(QStringLiteral("简易翻译器 — Ctrl+Alt+T 翻译选中文本"));

    auto *menu = new QMenu(this);
    menu->addAction(QStringLiteral("显示主窗口"), this, &MainWindow::showFromTray);
    m_actSel = menu->addAction(QStringLiteral("划词翻译(选中后点“译”)"));
    m_actSel->setCheckable(true);
    m_actSel->setChecked(true);
    menu->addAction(QStringLiteral("Ctrl+Alt+T:翻译选中文本"))->setEnabled(false);
    m_capture->addToMenu(menu);
    menu->addSeparator();
    menu->addAction(QStringLiteral("退出"), qApp, &QApplication::quit);
    m_tray->setContextMenu(menu);

    connect(m_tray, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick)
            showFromTray();
    });
    m_tray->show();
}

void MainWindow::showFromTray()
{
    showNormal();
    raise();
    activateWindow();
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    saveSettings();
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        e->accept();
        qApp->quit();
        return;
    }
    e->ignore();
    hide();
    if (!m_tipShown) {
        m_tipShown = true;
        m_tray->showMessage(QStringLiteral("简易翻译器"),
                            QStringLiteral("已最小化到托盘,右键托盘图标可退出"),
                            QSystemTrayIcon::Information, 3000);
    }
}

// ---------------------------------------------------------------- 设置
void MainWindow::loadSettings()
{
    QSettings s;
    int i = m_srcLang->findData(s.value(QStringLiteral("srcLang"), QStringLiteral("auto")));
    if (i >= 0) m_srcLang->setCurrentIndex(i);
    i = m_dstLang->findData(s.value(QStringLiteral("dstLang"), QStringLiteral("en")));
    if (i >= 0) m_dstLang->setCurrentIndex(i);
#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
    m_engine->setCurrentIndex(qBound(0, s.value(QStringLiteral("engine"), 0).toInt(), 2));
    m_nllbModelPath->setText(
        s.value(QStringLiteral("nllbModelPath"), defaultNllbModelPath()).toString());
    m_tr->setModelPath(m_nllbModelPath->text());
    m_selTr->setModelPath(m_nllbModelPath->text());
#else
    m_engine->setCurrentIndex(qBound(0, s.value(QStringLiteral("engine"), 0).toInt(), 1));
#endif
    m_auto->setChecked(s.value(QStringLiteral("autoTranslate"), false).toBool());
    m_actSel->setChecked(s.value(QStringLiteral("selectionTranslate"), true).toBool());
}

void MainWindow::saveSettings()
{
    QSettings s;
    s.setValue(QStringLiteral("srcLang"), langCode(m_srcLang));
    s.setValue(QStringLiteral("dstLang"), langCode(m_dstLang));
    s.setValue(QStringLiteral("engine"), m_engine->currentIndex());
#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
    s.setValue(QStringLiteral("nllbModelPath"), m_nllbModelPath->text().trimmed());
#endif
    s.setValue(QStringLiteral("autoTranslate"), m_auto->isChecked());
    s.setValue(QStringLiteral("selectionTranslate"), m_actSel->isChecked());
}

// ---------------------------------------------------------------- 主窗口翻译
void MainWindow::translate()
{
    m_timer->stop();
    const QString text = m_src->toPlainText().trimmed();
    if (text.isEmpty()) {
        m_tr->cancel();
        m_dst->clear();
        m_btnTr->setEnabled(true);
        m_status->setText(QStringLiteral("请输入文本"));
        return;
    }
    m_btnTr->setEnabled(false);
    m_status->setText(QStringLiteral("翻译中…"));
    m_mainId = m_tr->translate(text, langCode(m_srcLang), langCode(m_dstLang),
                               Translator::Engine(m_engine->currentIndex()));
}

void MainWindow::onMainFinished(int id, const QString &result, const QString &detected)
{
    if (id != m_mainId) return;
    m_btnTr->setEnabled(true);
    m_detected = detected;
    m_dst->setPlainText(result);
    QString extra;
    if (langCode(m_srcLang) == QLatin1String("auto") && !detected.isEmpty())
        extra = QStringLiteral(",检测到源语言:%1").arg(detected);
    m_status->setText(QStringLiteral("完成%1").arg(extra));
}

void MainWindow::onMainFailed(int id, const QString &error)
{
    if (id != m_mainId) return;
    m_btnTr->setEnabled(true);
    m_status->setText(QStringLiteral("请求失败:%1").arg(error));
}

void MainWindow::swapLanguages()
{
    QString srcCode = langCode(m_srcLang);
    if (srcCode == QLatin1String("auto")) srcCode = m_detected;
    if (srcCode.isEmpty()) {
        m_status->setText(QStringLiteral("源语言未知,无法交换"));
        return;
    }
    const int newSrc = m_srcLang->findData(langCode(m_dstLang));
    const int newDst = m_dstLang->findData(srcCode);
    if (newSrc < 0 || newDst < 0) return;

    m_srcLang->setCurrentIndex(newSrc);
    m_dstLang->setCurrentIndex(newDst);
    const QString a = m_src->toPlainText();
    const QString b = m_dst->toPlainText();
    m_src->setPlainText(b);
    m_dst->setPlainText(a);
    m_timer->stop();
}

// ---------------------------------------------------------------- 划词翻译
void MainWindow::onSelectionGesture()
{
    if (!m_actSel->isChecked()) return;
    if (WinUtil::foregroundIsSelf()) return;          // 在自己的窗口里选词不处理
    m_trigger->showNear(QCursor::pos());
}

void MainWindow::onMousePressed()
{
    if (m_trigger->isVisible() && !m_trigger->geometry().contains(QCursor::pos()))
        m_trigger->hide();
}

void MainWindow::onHotkey(int id)
{
    if (id == CaptureController::kHotkeyId) {
        m_trigger->hide();
        m_popup->hide();
        m_capture->start();
        return;
    }
    if (id != 1) return;
    m_trigger->hide();
    startGrab(QCursor::pos());
}

void MainWindow::startGrab(const QPoint &anchor)
{
    m_anchor = anchor;
    m_grabber->grab();
}

void MainWindow::onGrabbed(const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) {
        m_popup->showAt(m_anchor, QString());
        m_popup->setError(QStringLiteral("没有获取到选中的文本"));
        return;
    }
    m_popup->showAt(m_anchor, t);
    // 含中文 → 译成英文,其他 → 译成简体中文
    m_selTarget = hasChinese(t) ? QStringLiteral("en") : QStringLiteral("zh-CN");
    m_selId = m_selTr->translate(t.left(4000), QStringLiteral("auto"), m_selTarget,
                                 Translator::Engine(m_engine->currentIndex()));
}

void MainWindow::onSelFinished(int id, const QString &result, const QString &detected)
{
    if (id != m_selId) return;
    const QString from = detected.isEmpty() ? QStringLiteral("auto") : detected;
    m_popup->setResult(result, QStringLiteral("%1 → %2").arg(from, m_selTarget));
}

void MainWindow::onSelFailed(int id, const QString &error)
{
    if (id != m_selId) return;
    m_popup->setError(QStringLiteral("翻译失败:%1").arg(error));
}
