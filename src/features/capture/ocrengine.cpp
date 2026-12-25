#include "ocrengine.h"

#include <QDir>
#include <QFile>

#ifdef SIMPLETRANSLATOR_WITH_RAPIDOCR
#include <OcrLiteCApi.h>

#include <QByteArray>
#include <QMutex>
#include <QMutexLocker>
#include <QStringList>
#include <QThread>

#include <exception>
#include <limits>
#include <windows.h>

namespace {

class OcrRuntime
{
public:
    ~OcrRuntime()
    {
        if (handle)
            OcrDestroy(handle);
    }

    QMutex mutex;
    OCR_HANDLE handle = nullptr;
    QString loadedPath;
};

OcrRuntime &runtime()
{
    static OcrRuntime instance;
    return instance;
}

struct OcrResultGuard
{
    OCR_RESULT result{};
    ~OcrResultGuard() { OcrFreeResult(&result); }
};

QString asciiPath(const QString &path)
{
    const QString nativePath = QDir::toNativeSeparators(path);
    if (nativePath.toLatin1() == nativePath.toUtf8())
        return nativePath;

    const DWORD required = GetShortPathNameW(
        reinterpret_cast<LPCWSTR>(nativePath.utf16()), nullptr, 0);
    if (required == 0)
        return {};

    QString shortPath;
    shortPath.resize(int(required));
    const DWORD written = GetShortPathNameW(
        reinterpret_cast<LPCWSTR>(nativePath.utf16()),
        reinterpret_cast<LPWSTR>(shortPath.data()), required);
    if (written == 0 || written >= required)
        return {};
    shortPath.resize(int(written));
    if (shortPath.toLatin1() != shortPath.toUtf8())
        return {};
    return shortPath;
}

QString modelFile(const QString &root, const QString &name)
{
    const QString path = QDir(root).filePath(name);
    return QFile::exists(path) ? asciiPath(path) : QString();
}

} // namespace
#endif

OcrEngine::Result OcrEngine::recognize(const QImage &source, const QString &modelPath)
{
#ifndef SIMPLETRANSLATOR_WITH_RAPIDOCR
    Q_UNUSED(source);
    Q_UNUSED(modelPath);
    return {{}, QStringLiteral("此版本未启用 RapidOcrOnnx")};
#else
    const QString detPath = modelFile(modelPath, QStringLiteral("ch_PP-OCRv4_det_mobile.onnx"));
    const QString clsPath = modelFile(modelPath, QStringLiteral("ch_ppocr_mobile_v2.0_cls_infer.onnx"));
    const QString recPath = modelFile(modelPath, QStringLiteral("ch_PP-OCRv4_rec_mobile.onnx"));
    const QString keysPath = modelFile(modelPath, QStringLiteral("ppocr_keys_v1.txt"));
    if (detPath.isEmpty() || clsPath.isEmpty() || recPath.isEmpty() || keysPath.isEmpty())
        return {{}, QStringLiteral("OCR 模型文件缺失，或当前 Windows 磁盘未提供可用的 ASCII 短路径")};

    OcrRuntime &state = runtime();
    QMutexLocker lock(&state.mutex);
    try {
        if (state.loadedPath != modelPath) {
            if (state.handle) {
                OcrDestroy(state.handle);
                state.handle = nullptr;
            }
            const QByteArray det = detPath.toLatin1();
            const QByteArray cls = clsPath.toLatin1();
            const QByteArray rec = recPath.toLatin1();
            const QByteArray keys = keysPath.toLatin1();
            state.handle = OcrInit(
                det.constData(), cls.constData(), rec.constData(), keys.constData(),
                qMax(1, QThread::idealThreadCount() / 2));
            if (!state.handle)
                return {{}, QStringLiteral("RapidOcrOnnx 初始化失败")};
            state.loadedPath = modelPath;
        }

        const QImage rgba = source.convertToFormat(QImage::Format_RGBA8888);
        if (rgba.isNull())
            return {{}, QStringLiteral("无法转换截图格式")};
        OCR_INPUT input{};
        input.data = const_cast<uint8_t *>(rgba.constBits());
        input.type = 0;
        input.channels = 4;
        input.width = rgba.width();
        input.height = rgba.height();
        input.dataLength = long(rgba.sizeInBytes());

        OCR_PARAM params{};
        params.padding = 20;
        params.maxSideLen = 1280;
        params.boxScoreThresh = 0.5f;
        params.boxThresh = 0.3f;
        params.unClipRatio = 2.0f;
        params.doAngle = 1;
        params.mostAngle = 1;

        OcrResultGuard resultGuard;
        if (!OcrDetectInput(state.handle, &input, &params, &resultGuard.result))
            return {{}, QStringLiteral("未识别到文字")};

        QStringList lines;
        for (unsigned long long i = 0; i < resultGuard.result.textBlocksLength; ++i) {
            const TEXT_BLOCK &block = resultGuard.result.textBlocks[i];
            if (block.text && block.textLength > 1) {
                const int textSize = int(qMin(
                    block.textLength - 1,
                    static_cast<unsigned long long>(std::numeric_limits<int>::max())));
                const QString line = QString::fromUtf8(
                    reinterpret_cast<const char *>(block.text), textSize).trimmed();
                if (!line.isEmpty())
                    lines.append(line);
            }
        }
        if (lines.isEmpty())
            return {{}, QStringLiteral("未识别到文字")};
        return {lines.join(QLatin1Char('\n')), {}};
    } catch (const std::exception &error) {
        return {{}, QString::fromUtf8(error.what())};
    } catch (...) {
        return {{}, QStringLiteral("RapidOcrOnnx 推理失败")};
    }
#endif
}
