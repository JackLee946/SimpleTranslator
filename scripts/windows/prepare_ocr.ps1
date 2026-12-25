$ErrorActionPreference = "Stop"

$modelDir = Join-Path $PSScriptRoot "..\..\models\rapidocr-ppocrv4"
$modelDir = [IO.Path]::GetFullPath($modelDir)
New-Item -ItemType Directory -Force -Path $modelDir | Out-Null

$models = @(
    @{
        Name = "ch_PP-OCRv4_det_mobile.onnx"
        Url = "https://www.modelscope.cn/models/RapidAI/RapidOCR/resolve/v3.10.0/onnx/PP-OCRv4/det/ch_PP-OCRv4_det_mobile.onnx"
        Sha256 = "d2a7720d45a54257208b1e13e36a8479894cb74155a5efe29462512d42f49da9"
    },
    @{
        Name = "ch_PP-OCRv4_rec_mobile.onnx"
        Url = "https://www.modelscope.cn/models/RapidAI/RapidOCR/resolve/v3.10.0/onnx/PP-OCRv4/rec/ch_PP-OCRv4_rec_mobile.onnx"
        Sha256 = "48fc40f24f6d2a207a2b1091d3437eb3cc3eb6b676dc3ef9c37384005483683b"
    },
    @{
        Name = "ch_ppocr_mobile_v2.0_cls_infer.onnx"
        Url = "https://www.modelscope.cn/models/RapidAI/RapidOCR/resolve/v3.10.0/onnx/PP-OCRv4/cls/ch_ppocr_mobile_v2.0_cls_mobile.onnx"
        Sha256 = "e47acedf663230f8863ff1ab0e64dd2d82b838fceb5957146dab185a89d6215c"
    }
)

foreach ($model in $models) {
    $target = Join-Path $modelDir $model.Name
    if ((Test-Path $target) -and
        (Get-FileHash -Algorithm SHA256 $target).Hash.ToLowerInvariant() -eq $model.Sha256) {
        continue
    }

    $temporary = "$target.download"
    Remove-Item -Force -ErrorAction SilentlyContinue $temporary
    Invoke-WebRequest -Uri $model.Url -OutFile $temporary
    $actual = (Get-FileHash -Algorithm SHA256 $temporary).Hash.ToLowerInvariant()
    if ($actual -ne $model.Sha256) {
        Remove-Item -Force -ErrorAction SilentlyContinue $temporary
        throw "SHA-256 mismatch for $($model.Name)"
    }
    Move-Item -Force $temporary $target
}

$dictionary = Join-Path $modelDir "ppocr_keys_v1.txt"
$dictionaryHash = "28b2362ad4ab2dc38769aa72feb535e3a9ddb3fd2a7585a05920e6393b1dc7f7"
if (-not (Test-Path $dictionary) -or
    (Get-FileHash -Algorithm SHA256 $dictionary).Hash.ToLowerInvariant() -ne $dictionaryHash) {
    $temporary = "$dictionary.download"
    Invoke-WebRequest `
        -Uri "https://raw.githubusercontent.com/RapidAI/RapidOcrOnnx/1.2.3/models/ppocr_keys_v1.txt" `
        -OutFile $temporary
    $actual = (Get-FileHash -Algorithm SHA256 $temporary).Hash.ToLowerInvariant()
    if ($actual -ne $dictionaryHash) {
        Remove-Item -Force -ErrorAction SilentlyContinue $temporary
        throw "SHA-256 mismatch for ppocr_keys_v1.txt"
    }
    Move-Item -Force $temporary $dictionary
}
