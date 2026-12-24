#pragma once
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>

class QNetworkReply;

// 翻译后端封装:一个实例同时只有一个在途请求,新请求会取消旧请求
class Translator : public QObject
{
    Q_OBJECT
public:
    enum Engine { Google = 0, MyMemory = 1, NLLB = 2 };

    explicit Translator(QObject *parent = nullptr);

    static QString guessSource(const QString &text);   // 简单的 CJK 判断
    void setModelPath(const QString &path);

    int  translate(const QString &text, const QString &sl, const QString &tl, Engine engine);
    void cancel();

signals:
    void finished(int id, const QString &result, const QString &detected);
    void failed(int id, const QString &error);

private slots:
    void onFinished();

private:
    QNetworkAccessManager m_nam;
    QNetworkReply        *m_reply = nullptr;
    QTimer                m_timeout;
    int                   m_nextId = 0;
    int                   m_activeNllbId = 0;
    QString               m_modelPath;
};
