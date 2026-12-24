# SimpleTranslator 本地 NLLB-200

本项目可使用 `facebook/nllb-200-distilled-600M` 在本机翻译，不再依赖 Google 或 MyMemory。

## 启动本地翻译服务

在 Windows 上执行：

```bat
scripts\windows\start_nllb_server.bat
```

首次启动会从 Hugging Face 下载约 2.4 GB 模型到仓库的 `models/nllb-200-distilled-600M/`；下载完成后，服务监听 `127.0.0.1:7860`。该目录已加入 `.gitignore`，权重只保存在本机，不会被 Git 提交。

也可以手动启动：

```bat
python -m pip install -r server\requirements-nllb.txt
python server\nllb_server.py
```

可使用 CUDA：

```bat
python -c "import torch; print(torch.cuda.is_available())"
```

如果返回 `True`，服务会自动使用显卡。

## 在 SimpleTranslator 中使用

1. 启动本地翻译服务。
2. 打开软件，在“引擎”中选择 `NLLB-200（本地）`。
3. 地址保持为 `http://127.0.0.1:7860`。
4. 选择源语言和目标语言后翻译。

配置会保存到 Qt 应用设置中。地址和翻译请求只会访问本机回环地址。

## 模型缓存

默认使用仓库内的模型目录。可以通过环境变量指定另一个本地模型目录或 Hugging Face 模型 ID：

```bat
set NLLB_MODEL=D:\models\nllb-200-distilled-600M
python server\nllb_server.py
```
