# SimpleTranslator

一个基于 Qt 5 的 Windows 桌面翻译工具，支持主窗口翻译、划词翻译和截图标注。

## 目录结构

```text
SimpleTranslator/
├── src/
│   ├── app/                 # 应用入口
│   ├── ui/                  # 主窗口界面
│   ├── core/                # 翻译服务封装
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

## 本地 NLLB 翻译

NLLB 在客户端进程内运行，无需启动本地服务。模型准备和 C++ 依赖配置见：

[docs/NLLB.md](docs/NLLB.md)。
