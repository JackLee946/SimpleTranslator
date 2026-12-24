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
├── server/
│   ├── nllb_server.py       # 本地 NLLB 翻译服务
│   └── requirements-nllb.txt
├── scripts/windows/         # Windows 构建与启动脚本
├── docs/                    # 项目文档
└── SimpleTranslator.pro     # qmake 项目入口
```

## 构建

在 Windows 上运行：

```bat
scripts\windows\build.bat
```

构建脚本使用的 Visual Studio、Qt 和 jom 路径可能需要按本机环境调整。

## 本地翻译服务

启动本地 NLLB 服务：

```bat
scripts\windows\start_nllb_server.bat
```

详细配置、模型缓存和使用说明见 [docs/NLLB.md](docs/NLLB.md)。
