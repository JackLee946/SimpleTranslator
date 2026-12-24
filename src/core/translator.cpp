#include "translator.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

namespace {

QString nllbLanguage(const QString &language)
{
    if (language == QLatin1String("zh-CN")) return QStringLiteral("zho_Hans");
    if (language == QLatin1String("zh-TW")) return QStringLiteral("zho_Hant");
    if (language == QLatin1String("en"))    return QStringLiteral("eng_Latn");
    if (language == QLatin1String("ja"))    return QStringLiteral("jpn_Jpan");
    if (language == QLatin1String("ko"))    return QStringLiteral("kor_Hang");
    if (language == QLatin1String("fr"))    return QStringLiteral("fra_Latn");
    if (language == QLatin1String("de"))    return QStringLiteral("deu_Latn");
    if (language == QLatin1String("es"))    return QStringLiteral("spa_Latn");
    if (language == QLatin1String("ru"))    return QStringLiteral("rus_Cyrl");
    return {};
}

} // namespace

Translator::Translator(QObject *parent) : QObject(parent)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(15000);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (!m_reply) return;
        const int id = m_reply->property("id").toInt();
        cancel();
        emit failed(id, QStringLiteral("请求超时"));
    });
}

QString Translator::guessSource(const QString &text)
{
    bool kana = false, hangul = false, han = false;
    for (const QChar &c : text) {
        const ushort u = c.unicode();
        if (u >= 0x3040 && u <= 0x30FF) kana = true;
        else if (u >= 0xAC00 && u <= 0xD7AF) hangul = true;
        else if (u >= 0x4E00 && u <= 0x9FFF) han = true;
    }
    if (kana)   return QStringLiteral("ja");
    if (hangul) return QStringLiteral("ko");
    if (han)    return QStringLiteral("zh-CN");
    return QStringLiteral("en");
}

void Translator::cancel()
{
    m_timeout.stop();
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void Translator::setEndpoint(const QString &endpoint)
{
    m_endpoint = endpoint.trimmed();
    if (m_endpoint.isEmpty())
        m_endpoint = QStringLiteral("http://127.0.0.1:7860");
}

int Translator::translate(const QString &text, const QString &sl, const QString &tl, Engine engine)
{
    cancel();
    const int id = ++m_nextId;
    QNetworkReply *reply = nullptr;

    if (engine == NLLB) {
        const QString source = (sl == QLatin1String("auto")) ? guessSource(text) : sl;
        QUrl url(m_endpoint);
        url.setPath(QStringLiteral("/translate"));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        QJsonObject body;
        body.insert(QStringLiteral("text"), text);
        body.insert(QStringLiteral("src_lang"), nllbLanguage(source));
        body.insert(QStringLiteral("tgt_lang"), nllbLanguage(tl));
        reply = m_nam.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
        reply->setProperty("source", source);
        m_timeout.setInterval(120000);
    } else if (engine == Google) {
        QUrl url(QStringLiteral("https://translate.googleapis.com/translate_a/single"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("client"), QStringLiteral("gtx"));
        q.addQueryItem(QStringLiteral("sl"), sl);
        q.addQueryItem(QStringLiteral("tl"), tl);
        q.addQueryItem(QStringLiteral("dt"), QStringLiteral("t"));
        url.setQuery(q);

        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
        req.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0");
        reply = m_nam.post(req, "q=" + QUrl::toPercentEncoding(text));
        m_timeout.setInterval(15000);
    } else {
        const QString from = (sl == QLatin1String("auto")) ? guessSource(text) : sl;
        QUrl url(QStringLiteral("https://api.mymemory.translated.net/get"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("q"), text);
        q.addQueryItem(QStringLiteral("langpair"), from + QLatin1Char('|') + tl);
        url.setQuery(q);
        reply = m_nam.get(QNetworkRequest(url));
        m_timeout.setInterval(15000);
    }

    reply->setProperty("engine", int(engine));
    reply->setProperty("id", id);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, &Translator::onFinished);
    m_timeout.start();
    return id;
}

void Translator::onFinished()
{
    auto *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply) return;
    if (reply == m_reply) m_reply = nullptr;
    m_timeout.stop();
    reply->deleteLater();

    const int id = reply->property("id").toInt();
    if (reply->error() != QNetworkReply::NoError) {
        emit failed(id, reply->errorString());
        return;
    }

    const QByteArray data = reply->readAll();
    QString result, detected;

    const int engine = reply->property("engine").toInt();
    if (engine == Google) {
        // [[["译文","原文",...],...], null, "检测语言", ...]
        const QJsonArray root = QJsonDocument::fromJson(data).array();
        const QJsonArray segs = root.at(0).toArray();
        for (const QJsonValue &s : segs)
            result += s.toArray().at(0).toString();
        detected = root.at(2).toString();
    } else if (engine == NLLB) {
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        if (obj.contains(QStringLiteral("detail"))) {
            emit failed(id, obj.value(QStringLiteral("detail")).toString());
            return;
        }
        result = obj.value(QStringLiteral("translatedText")).toString();
        const QString source = reply->property("source").toString();
        detected = source;
    } else {
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        const int status = obj.value(QStringLiteral("responseStatus")).toVariant().toInt();
        result = obj.value(QStringLiteral("responseData")).toObject()
                     .value(QStringLiteral("translatedText")).toString();
        if (status != 200) {
            emit failed(id, obj.value(QStringLiteral("responseDetails")).toString());
            return;
        }
    }

    if (result.isEmpty())
        emit failed(id, QStringLiteral("没有拿到翻译结果"));
    else
        emit finished(id, result, detected);
}
