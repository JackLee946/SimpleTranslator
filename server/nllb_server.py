import os
from pathlib import Path

import torch
from fastapi import FastAPI, HTTPException
from pydantic import BaseModel
from huggingface_hub import snapshot_download
from transformers import AutoModelForSeq2SeqLM, AutoTokenizer


MODEL_ID = "facebook/nllb-200-distilled-600M"
PROJECT_ROOT = Path(__file__).resolve().parents[1]
MODEL_DIR = PROJECT_ROOT / "models" / "nllb-200-distilled-600M"
MODEL_OVERRIDE = os.getenv("NLLB_MODEL")
MODEL_SOURCE = MODEL_OVERRIDE or str(MODEL_DIR)
DEVICE = "cuda" if torch.cuda.is_available() else "cpu"

if MODEL_OVERRIDE and Path(MODEL_OVERRIDE).is_dir():
    model_path = MODEL_SOURCE
else:
    model_path = snapshot_download(
        repo_id=MODEL_OVERRIDE or MODEL_ID,
        local_dir=str(MODEL_DIR),
    )

tokenizer = AutoTokenizer.from_pretrained(model_path)
model = AutoModelForSeq2SeqLM.from_pretrained(
    model_path,
    torch_dtype=torch.float16 if DEVICE == "cuda" else torch.float32,
)
model.to(DEVICE)
model.eval()

app = FastAPI(title="SimpleTranslator NLLB-200")


class TranslationRequest(BaseModel):
    text: str
    src_lang: str
    tgt_lang: str


def guess_language(text: str) -> str:
    for char in text:
        code = ord(char)
        if 0x3040 <= code <= 0x30FF:
            return "jpn_Jpan"
        if 0xAC00 <= code <= 0xD7AF:
            return "kor_Hang"
        if 0x4E00 <= code <= 0x9FFF:
            return "zho_Hans"
    return "eng_Latn"


@app.get("/health")
def health():
    return {
        "status": "ok",
        "model": MODEL_SOURCE,
        "device": DEVICE,
    }


@app.post("/translate")
def translate(request: TranslationRequest):
    text = request.text.strip()
    if not text:
        raise HTTPException(status_code=400, detail="text is empty")

    src_lang = request.src_lang or guess_language(text)
    tgt_lang = request.tgt_lang
    if src_lang not in tokenizer.lang_code_to_id:
        raise HTTPException(status_code=400, detail=f"Unsupported source language: {src_lang}")
    if tgt_lang not in tokenizer.lang_code_to_id:
        raise HTTPException(status_code=400, detail=f"Unsupported target language: {tgt_lang}")

    tokenizer.src_lang = src_lang
    inputs = tokenizer(text, return_tensors="pt", truncation=True, max_length=512)
    inputs = {name: value.to(DEVICE) for name, value in inputs.items()}

    forced_bos_id = tokenizer.convert_tokens_to_ids(tgt_lang)
    with torch.inference_mode():
        generated = model.generate(
            **inputs,
            forced_bos_token_id=forced_bos_id,
            max_new_tokens=512,
            num_beams=4,
        )

    translated = tokenizer.batch_decode(generated, skip_special_tokens=True)[0]
    return {
        "translatedText": translated,
        "src_lang": src_lang,
        "tgt_lang": tgt_lang,
    }


if __name__ == "__main__":
    import uvicorn

    uvicorn.run(app, host="127.0.0.1", port=7860)
