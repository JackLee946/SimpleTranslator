# SimpleTranslator

一个基于 Qt 5 的 Windows 桌面翻译工具，支持主窗口翻译、划词翻译和截图标注。

## 目录结构

```text
SimpleTranslator/
├── src/
│   ├── app/                 # 应用入口
│   ├── ui/                  # 主窗口界面
│   ├── core/                # 翻译引擎封装
│   ├── platform/            # Windows 平台钩子与热键
│   └── features/
│       ├── selection/       # 划词翻译浮窗
│       └── capture/         # 截图功能
├── scripts/
│   ├── prepare_nllb_model.py
│   ├── requirements-nllb.txt
│   └── windows/             # Windows 构建与模型准备脚本
├── docs/                    # 项目文档
└── SimpleTranslator.pro     # qmake 项目入口
```

## 构建

在 Windows 上运行：

```bat
scripts\windows\build.bat
```

构建脚本使用的 Visual Studio、Qt 和 jom 路径可能需要按本机环境调整。

## 截图 OCR

按 `Ctrl+Alt+S` 截图并框选区域，使用工具栏的“识别”按钮可识别其中的文字。识别完成后会自动填入主窗口并调用本地 NLLB 翻译。OCR 使用 RapidOcrOnnx C++/ONNX Runtime 和 PP-OCRv4 模型，在应用进程内执行，不启动 Python 或其他 OCR 子进程。

首次使用前运行 `scripts\windows\prepare_ocr.bat` 下载并校验 OCR 模型。模型放在 `models\rapidocr-ppocrv4\`，识别过程完全离线。工程已集成 RapidOcrOnnx 1.2.3 的 MSVC 2019 x64 原生运行库；它使用 Apache-2.0 许可证，许可证与运行库一并放在 `deps\rapidocr\`。

## 本地 NLLB 翻译

NLLB 在客户端进程内运行，无需启动本地服务。模型准备和 C++ 依赖配置见：

[docs/NLLB.md](docs/NLLB.md)。
