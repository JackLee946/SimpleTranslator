#include "selectionpopup.h"

#include <QApplication>
#include <QClipboard>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

#include <windows.h>

// ------------------------------------------------------------ TriggerButton
TriggerButton::TriggerButton(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                          | Qt::WindowDoesNotAcceptFocus)
{
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(28, 28);
    setCursor(Qt::PointingHandCursor);
    setToolTip(QStringLiteral("翻译选中文本"));

    m_hideTimer.setSingleShot(true);
    m_hideTimer.setInterval(4000);
    connect(&m_hideTimer, &QTimer::timeout, this, &QWidget::hide);
}

void TriggerButton::showNear(const QPoint &cursor)
{
    QScreen *s = QGuiApplication::screenAt(cursor);
    if (!s) s = QGuiApplication::primaryScreen();
    const QRect r = s->availableGeometry();

    QPoint p = cursor + QPoint(12, 12);
    if (p.x() + width()  > r.right())  p.setX(r.right()  - width());
    if (p.y() + height() > r.bottom()) p.setY(r.bottom() - height());
    move(p);
    show();
    raise();
    m_hideTimer.start();
}

void TriggerButton::showEvent(QShowEvent *)
{
    // 不抢焦点:这样点击按钮时,源程序仍是前台,Ctrl+C 才会发到它
    HWND h = reinterpret_cast<HWND>(winId());
    const LONG_PTR ex = GetWindowLongPtr(h, GWL_EXSTYLE);
    SetWindowLongPtr(h, GWL_EXSTYLE, ex | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
}

void TriggerButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(255, 255, 255), 1.5));
    p.setBrush(QColor("#2f7df6"));
    p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 6, 6);

    QFont f = font();
    f.setBold(true);
    f.setPixelSize(16);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(rect(), Qt::AlignCenter, QStringLiteral("译"));
}

void TriggerButton::mousePressEvent(QMouseEvent *)
{
    hide();
    emit clicked();
}

// -------------------------------------------------------------- ResultPopup
ResultPopup::ResultPopup(QWidget *parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QStringLiteral(
        "ResultPopup{background:#ffffff;border:1px solid #b8b8b8;}"
        "QLabel{background:transparent;}"));
    setFixedWidth(380);

    m_src = new QLabel;
    m_src->setWordWrap(true);
    m_src->setStyleSheet(QStringLiteral("color:#888888;font-size:12px;"));

    m_dst = new QLabel;
    m_dst->setWordWrap(true);
    m_dst->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_dst->setStyleSheet(QStringLiteral("color:#202020;font-size:15px;"));

    m_info = new QLabel;
    m_info->setStyleSheet(QStringLiteral("color:#999999;font-size:11px;"));

    m_copy = new QPushButton(QStringLiteral("复制"));
    m_open = new QPushButton(QStringLiteral("在主窗口打开"));

    auto *btns = new QHBoxLayout;
    btns->addWidget(m_info, 1);
    btns->addWidget(m_open);
    btns->addWidget(m_copy);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(6);
    lay->addWidget(m_src);
    lay->addWidget(m_dst);
    lay->addLayout(btns);

    connect(m_copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_result);
        hide();
    });
    connect(m_open, &QPushButton::clicked, this, [this] {
        hide();
        emit openMainRequested(m_source, m_result);
    });
}

void ResultPopup::showAt(const QPoint &anchor, const QString &source)
{
    m_anchor = anchor;
    m_source = source;
    m_result.clear();

    QString s = source.simplified();
    if (s.size() > 100) s = s.left(100) + QStringLiteral("…");
    m_src->setText(s);
    m_src->setVisible(!s.isEmpty());
    m_dst->setText(QStringLiteral("翻译中…"));
    m_info->clear();
    m_copy->setEnabled(false);
    m_open->setEnabled(false);

    relayout();
    show();
}

void ResultPopup::setResult(const QString &text, const QString &info)
{
    m_result = text;
    m_dst->setText(text);
    m_info->setText(info);
    m_copy->setEnabled(true);
    m_open->setEnabled(true);
    relayout();
}

void ResultPopup::setError(const QString &error)
{
    m_dst->setText(error);
    relayout();
}

void ResultPopup::relayout()
{
    adjustSize();
    QScreen *s = QGuiApplication::screenAt(m_anchor);
    if (!s) s = QGuiApplication::primaryScreen();
    const QRect r = s->availableGeometry();

    QPoint p = m_anchor + QPoint(0, 6);
    if (p.y() + height() > r.bottom())
        p.setY(m_anchor.y() - height() - 6);          // 下方放不下就放到上方
    if (p.x() + width() > r.right()) p.setX(r.right() - width());
    if (p.x() < r.left()) p.setX(r.left());
    if (p.y() < r.top())  p.setY(r.top());
    move(p);
}
