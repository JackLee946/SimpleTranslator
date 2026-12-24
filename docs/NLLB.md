# SimpleTranslator 本地 NLLB-200

NLLB-200 在翻译客户端进程内通过 CTranslate2 C++ 库执行，不需要启动本地 HTTP 服务。翻译时不访问网络。

## 准备模型

Windows 上先执行：

```bat
scripts\windows\prepare_nllb_model.bat
```

该步骤需要网络，会下载 Hugging Face 上的 `facebook/nllb-200-distilled-600M`，转换成 CPU int8 格式，并写入仓库内的 `models/nllb-200-distilled-600M/`。转换后该目录同时包含 CTranslate2 模型和 SentencePiece tokenizer。

模型目录已加入 `.gitignore`，权重只留在本机，不会随代码提交。模型的使用和再分发请遵循其上游许可。

## 构建客户端

客户端构建时需提供 **CTranslate2 C++ 库**和 **SentencePiece C++ 库**（包含头文件及库文件），并配置环境变量指向它们的安装目录：

```bat
set CTRANSLATE2_ROOT=C:\deps\ctranslate2
set SENTENCEPIECE_ROOT=C:\deps\sentencepiece
qmake SimpleTranslator.pro
nmake
```

如果使用 MinGW，请换成对应工具链构建的库，并用 `mingw32-make`。运行程序时，确保两个库及其运行时依赖 DLL 能被 Windows 找到。

当 qmake 检测到两个环境变量时，客户端会启用 NLLB 引擎，并默认从仓库（或程序目录）下的 `models\nllb-200-distilled-600M` 读取模型；也可以在界面里指定其他模型目录。未配置 C++ 依赖时，Google 和 MyMemory 引擎仍可照常构建和使用。

NLLB 模型首次加载会占用一定内存，翻译在后台线程执行。当前转换为 CPU int8 推理，减少显存和 GPU 运行时依赖。
