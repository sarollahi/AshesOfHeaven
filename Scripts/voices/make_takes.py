"""Speak the audition lines with an openly licensed voice model, several takes of each.

  make_takes.py design OUTPUT SPEAKER...   Qwen3 VoiceDesign (Apache-2.0): follows a written acting direction
  make_takes.py strong OUTPUT SPEAKER...   Chatterbox (MIT): keeps the character's present voice and exaggerates it

Runs on a plain processor. Nothing here touches the game; choose_takes.py picks and joins the results.
"""
import json
from pathlib import Path
import sys
import time

import soundfile
import torch

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
AUDITION = json.loads((HERE / "audition.json").read_text())
TAKES = 4


def design(line: dict, model) -> list:
    voice = AUDITION["cast"][line["speaker"]]
    direction = f"{voice} {line['acting']} Raw, natural film acting with big changes in pitch, volume and pace. Not narration, not a calm reading."
    if line["speaker"] == "NARRATOR":
        direction = f"{voice} {line['acting']}"
    waves, rate = model.generate_voice_design(text=[line["text"]] * TAKES, language=["English"] * TAKES,
        instruct=[direction] * TAKES, max_new_tokens=300, temperature=0.95)
    return [(wave, rate) for wave in waves]


def reference(speaker: str, folder: Path) -> str:
    """Several seconds of the character as the game has it now, for the model to keep the voice."""
    import numpy
    lines = json.loads((ROOT / "Docs/DialogueVoices.json").read_text())["lines"]
    parts, seconds = [], 0.0
    for line in sorted((x for x in lines if x["speaker"] == speaker), key=lambda x: -x["duration"]):
        wave, rate = soundfile.read(ROOT / "Content/Ashes/Audio/Dialogue" / (line["asset_name"] + ".wav"))
        parts += [wave, numpy.zeros(rate // 4)]
        seconds += line["duration"]
        if seconds > 12.0:
            break
    path = folder / f"reference-{speaker}.wav"
    soundfile.write(path, numpy.concatenate(parts), rate)
    return str(path)


def strong(line: dict, model, folder: Path) -> list:
    voice = reference(line["speaker"], folder)
    takes = []
    for exaggeration, pace in ((0.7, 0.4), (0.9, 0.3), (1.1, 0.3), (1.3, 0.25)):
        wave = model.generate(line["text"], audio_prompt_path=voice, exaggeration=exaggeration, cfg_weight=pace, temperature=0.9)
        takes.append((wave.squeeze(0).cpu().numpy(), model.sr))
    return takes


def main() -> None:
    way, folder, speakers = sys.argv[1], Path(sys.argv[2]), sys.argv[3:]
    folder.mkdir(parents=True, exist_ok=True)
    started = time.time()
    if way == "design":
        from qwen_tts import Qwen3TTSModel
        model = Qwen3TTSModel.from_pretrained("Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign",
            revision="5ecdb67327fd37bb2e042aab12ff7391903235d3", device_map="cpu", dtype=torch.float32)
    else:
        from chatterbox.tts import ChatterboxTTS
        model = ChatterboxTTS.from_pretrained(device="cpu")
    print(f"model ready after {time.time() - started:.0f} s", flush=True)
    for index, line in enumerate(AUDITION["lines"]):
        if line["speaker"] not in speakers:
            continue
        torch.manual_seed(4100 + index)
        begun = time.time()
        takes = design(line, model) if way == "design" else strong(line, model, folder)
        for take, (wave, rate) in enumerate(takes):
            soundfile.write(folder / f"{way}-{index:02d}-{take}.wav", wave, rate)
        print(f"{line['speaker']} | {line['text'][:40]} | {[round(len(w) / r, 1) for w, r in takes]} s of speech in {time.time() - begun:.0f} s", flush=True)


if __name__ == "__main__":
    main()
