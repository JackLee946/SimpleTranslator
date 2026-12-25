param(
    [Parameter(Mandatory = $true)]
    [string]$ImagePath
)

$ErrorActionPreference = "Stop"
$utf8 = New-Object System.Text.UTF8Encoding($false)
[Console]::OutputEncoding = $utf8
[Console]::ErrorEncoding = $utf8

try {
    Add-Type -AssemblyName System.Runtime.WindowsRuntime

    [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime] | Out-Null
    [Windows.Graphics.Imaging.BitmapDecoder, Windows.Graphics.Imaging, ContentType = WindowsRuntime] | Out-Null
    [Windows.Media.Ocr.OcrEngine, Windows.Media.Ocr, ContentType = WindowsRuntime] | Out-Null
    [Windows.Globalization.Language, Windows.Globalization, ContentType = WindowsRuntime] | Out-Null

    $engine = $null
    foreach ($languageTag in @("zh-Hans-CN", "zh-Hant-TW", "en-US", "ja-JP", "ko-KR")) {
        $language = [Windows.Globalization.Language]::New($languageTag)
        if ([Windows.Media.Ocr.OcrEngine]::IsLanguageSupported($language)) {
            $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage($language)
            if ($engine) {
                break
            }
        }
    }

    if (-not $engine) {
        throw "No supported OCR language is installed."
    }

    $file = [Windows.Storage.StorageFile]::GetFileFromPathAsync($ImagePath).AsTask().Result
    $stream = $file.OpenAsync([Windows.Storage.FileAccessMode]::Read).AsTask().Result
    $decoder = [Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream).AsTask().Result
    $bitmap = $decoder.GetSoftwareBitmapAsync().AsTask().Result
    $recognition = $engine.RecognizeAsync($bitmap).AsTask().Result

    $text = @(
        foreach ($line in $recognition.Lines) {
            $line.Text
        }
    ) -join [Environment]::NewLine

    if ([string]::IsNullOrWhiteSpace($text)) {
        throw "No text was recognized."
    }

    [Console]::Out.Write($text)
    exit 0
}
catch {
    [Console]::Error.Write($_.Exception.Message)
    exit 1
}
