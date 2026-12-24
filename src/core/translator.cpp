#include "translator.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>

#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>

#include <ctranslate2/translator.h>
#include <sentencepiece_processor.h>

#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#endif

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

#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
struct NllbResult
{
    QString text;
    QString error;
};

struct NllbRuntime
{
    std::mutex mutex;
    std::unique_ptr<ctranslate2::Translator> translator;
    std::unique_ptr<sentencepiece::SentencePieceProcessor> tokenizer;
    QString modelPath;
};

NllbRuntime &nllbRuntime()
{
    static NllbRuntime runtime;
    return runtime;
}

NllbResult translateNllb(const QString &modelPath,
                          const QString &text,
                          const QString &source,
                          const QString &target)
{
    NllbRuntime &runtime = nllbRuntime();
    std::lock_guard<std::mutex> lock(runtime.mutex);
    if (runtime.modelPath != modelPath) {
        runtime.translator.reset();
        runtime.tokenizer.reset();
        const QString sentencePiecePath =
            QDir(modelPath).filePath(QStringLiteral("sentencepiece.bpe.model"));
        auto tokenizer = std::make_unique<sentencepiece::SentencePieceProcessor>();
        auto status = tokenizer->Load(sentencePiecePath.toStdString());
        if (!status.ok()) {
            return {{}, QString::fromStdString(status.ToString())};
        }
        try {
            auto translator = std::make_unique<ctranslate2::Translator>(
                modelPath.toStdString(),
                ctranslate2::Device::CPU,
                ctranslate2::ComputeType::INT8);
            runtime.tokenizer = std::move(tokenizer);
            runtime.translator = std::move(translator);
            runtime.modelPath = modelPath;
        } catch (const std::exception &error) {
            return {{}, QString::fromUtf8(error.what())};
        }
    }

    std::vector<std::string> tokens;
    auto status = runtime.tokenizer->Encode(text.toStdString(), &tokens);
    if (!status.ok())
        return {{}, QString::fromStdString(status.ToString())};

    std::vector<std::string> sourceTokens;
    sourceTokens.reserve(tokens.size() + 2);
    sourceTokens.emplace_back(source.toStdString());
    sourceTokens.insert(sourceTokens.end(), tokens.begin(), tokens.end());
    sourceTokens.emplace_back("</s>");

    try {
        const auto translated = runtime.translator->translate_batch(
            {sourceTokens},
            {{target.toStdString()}});
        if (translated.empty() || translated.front().hypotheses.empty())
            return {{}, QStringLiteral("NLLB 没有生成翻译结果")};

        auto outputTokens = translated.front().hypotheses.front();
        if (!outputTokens.empty() && outputTokens.front() == target.toStdString())
            outputTokens.erase(outputTokens.begin());
        if (!outputTokens.empty() && outputTokens.back() == "</s>")
            outputTokens.pop_back();
        std::string decoded;
        status = runtime.tokenizer->Decode(outputTokens, &decoded);
        if (!status.ok())
            return {{}, QString::fromStdString(status.ToString())};
        return {QString::fromStdString(decoded), {}};
    } catch (const std::exception &error) {
        return {{}, QString::fromUtf8(error.what())};
    }
}
#endif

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

void Translator::setModelPath(const QString &path)
{
    m_modelPath = path.trimmed();
}

void Translator::cancel()
{
    m_timeout.stop();
    m_activeNllbId = 0;
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

int Translator::translate(const QString &text, const QString &sl, const QString &tl, Engine engine)
{
    cancel();
    const int id = ++m_nextId;
    QNetworkReply *reply = nullptr;

    if (engine == NLLB) {
        const QString source = (sl == QLatin1String("auto")) ? guessSource(text) : sl;
#ifdef SIMPLETRANSLATOR_WITH_CTRANSLATE2
        const QString sourceCode = nllbLanguage(source);
        const QString targetCode = nllbLanguage(tl);
        if (sourceCode.isEmpty() || targetCode.isEmpty()) {
            QTimer::singleShot(0, this, [this, id] {
                emit failed(id, QStringLiteral("NLLB 不支持所选语言"));
            });
            return id;
        }
        if (m_modelPath.isEmpty()) {
            QTimer::singleShot(0, this, [this, id] {
                emit failed(id, QStringLiteral("未配置 NLLB 模型目录"));
            });
            return id;
        }
        m_activeNllbId = id;
        auto *watcher = new QFutureWatcher<NllbResult>(this);
        connect(watcher, &QFutureWatcher<NllbResult>::finished, this,
                [this, watcher, id, source] {
            NllbResult result;
            try {
                result = watcher->result();
            } catch (const std::exception &error) {
                result.error = QString::fromUtf8(error.what());
            }
            watcher->deleteLater();
            if (id != m_activeNllbId)
                return;
            m_activeNllbId = 0;
            if (!result.error.isEmpty())
                emit failed(id, result.error);
            else
                emit finished(id, result.text, source);
        });
        watcher->setFuture(QtConcurrent::run(
            translateNllb, m_modelPath, text, sourceCode, targetCode));
        return id;
#else
        QTimer::singleShot(0, this, [this, id] {
            emit failed(id, QStringLiteral("构建时未启用 CTranslate2"));
        });
        return id;
#endif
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
