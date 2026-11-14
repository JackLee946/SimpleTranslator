#pragma once
#include <QPoint>
#include <QTimer>
#include <QWidget>

class QLabel;
class QPushButton;

// 选中文本后出现在鼠标旁边的小"译"按钮(不抢焦点)
class TriggerButton : public QWidget
{
    Q_OBJECT
public:
    explicit TriggerButton(QWidget *parent = nullptr);
    void showNear(const QPoint &cursor);

signals:
    void clicked();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void showEvent(QShowEvent *) override;

private:
    QTimer m_hideTimer;
};

// 翻译结果小浮窗(点击窗外自动关闭)
class ResultPopup : public QWidget
{
    Q_OBJECT
public:
    explicit ResultPopup(QWidget *parent = nullptr);

    void showAt(const QPoint &anchor, const QString &source);
    void setResult(const QString &text, const QString &info);
    void setError(const QString &error);

signals:
    void openMainRequested(const QString &source, const QString &result);

private:
    void relayout();

    QLabel      *m_src  = nullptr;
    QLabel      *m_dst  = nullptr;
    QLabel      *m_info = nullptr;
    QPushButton *m_copy = nullptr;
    QPushButton *m_open = nullptr;
    QPoint       m_anchor;
    QString      m_source;
    QString      m_result;
};
