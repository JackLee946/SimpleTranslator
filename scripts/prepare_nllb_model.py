from pathlib import Path

from ctranslate2.converters import TransformersConverter
from transformers import AutoTokenizer


MODEL_ID = "facebook/nllb-200-distilled-600M"
MODEL_DIR = (
    Path(__file__).resolve().parent.parent
    / "models"
    / "nllb-200-distilled-600M"
)


def main() -> None:
    MODEL_DIR.mkdir(parents=True, exist_ok=True)

    converter = TransformersConverter(MODEL_ID)
    converter.convert(str(MODEL_DIR), quantization="int8", force=True)

    tokenizer = AutoTokenizer.from_pretrained(MODEL_ID)
    tokenizer.save_pretrained(MODEL_DIR)

    sentencepiece_model = MODEL_DIR / "sentencepiece.bpe.model"
    if not sentencepiece_model.is_file():
        raise RuntimeError(f"Tokenizer did not provide {sentencepiece_model.name}")

    print(f"NLLB-200 model prepared in: {MODEL_DIR}")


if __name__ == "__main__":
    main()
