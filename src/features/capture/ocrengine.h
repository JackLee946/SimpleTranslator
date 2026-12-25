#pragma once

#include <QImage>
#include <QString>

namespace OcrEngine {

struct Result
{
    QString text;
    QString error;
};

Result recognize(const QImage &image, const QString &modelPath);

} // namespace OcrEngine
