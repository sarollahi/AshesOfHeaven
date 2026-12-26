"""Speak every line of Chapter One with the characters' present voices, played with more feeling.

  speak_cast.py OUTPUT PART PARTS

Chatterbox (MIT) keeps the voice it hears in the game's own recordings and exaggerates the acting. The user
chose this way by ear on 2026-12-26; the takes in acting.json's "approved" are the ones the user heard and are not
made again. Runs on a plain processor. choose_cast.py picks the takes.
"""
import json
from pathlib import Path
import sys
import time

import librosa
import numpy
import soundfile
import torch

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
ACTING = json.loads((HERE / "acting.json").read_text())
LINES = json.loads((ROOT / "Docs/DialogueVoices.json").read_text())["lines"]
STEPS = ((-0.25, 0.5), (-0.1, 0.4), (0.0, 0.35), (0.0, 0.3), (0.1, 0.3), (0.2, 0.3), (0.3, 0.25))


def lines_of(part: int, parts: int) -> list:
    """The lines this machine speaks, shared out by length so that all machines finish together."""
    todo = [x for x in LINES if x["speaker"] != "CHILD" and x["text"] not in ACTING["approved"]]
    load = [0.0] * parts
    mine = []
    for line in sorted(todo, key=lambda x: (-x["duration"], x["asset_name"])):
        least = load.index(min(load))
        load[least] += line["duration"] + 1.5
        if least == part:
            mine.append(line)
    return mine


def reference(speaker: str, folder: Path) -> str:
    path = folder / f"reference-{speaker.replace(' ', '_')}.wav"
    if not path.exists():
        parts, seconds = [], 0.0
        for line in sorted((x for x in LINES if x["speaker"] == speaker), key=lambda x: -x["duration"]):
            wave, rate = soundfile.read(ROOT / "Content/Ashes/Audio/Dialogue" / (line["asset_name"] + ".wav"))
            parts += [wave, numpy.zeros(rate // 4)]
            seconds += line["duration"]
            if seconds > 12.0:
                break
        # A character with one short line is repeated, since the model wants several seconds of a voice.
        while seconds < 6.0:
            parts, seconds = parts * 2, seconds * 2
        soundfile.write(path, numpy.concatenate(parts), rate)
    return str(path)


def halves(wave, rate: int) -> list:
    """A line said twice, cut at the pause between: both halves."""
    found = librosa.effects.split(wave, top_db=32, frame_length=1024, hop_length=128)
    gaps = [(b[0] - a[1], a[1], b[0]) for a, b in zip(found, found[1:])]
    if not gaps or max(gaps)[0] < rate * 0.06:
        return []
    _, end, begin = max(gaps)
    return [wave[:end + rate // 50], wave[max(0, begin - rate // 50):]]


def main() -> None:
    folder, part, parts = Path(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
    folder.mkdir(parents=True, exist_ok=True)
    from chatterbox.tts import ChatterboxTTS
    model = ChatterboxTTS.from_pretrained(device="cpu")

    def likeness(wave, rate, voice):
        heard = librosa.resample(numpy.asarray(wave, dtype=numpy.float32), orig_sr=rate, target_sr=16000)
        return float(numpy.dot(model.ve.embeds_from_wavs([heard], sample_rate=16000, as_spk=True), voice))

    notes = []
    for line in lines_of(part, parts):
        text, name = line["text"], line["asset_name"]
        again = text in ACTING["again"]
        force = ACTING["lines"].get(text, ACTING["speakers"].get(line["speaker"], ACTING["usual"]))
        if line["speaker"] in ("OTHER LUCIAN", "NYSA"):
            force = min(force, ACTING["speakers"][line["speaker"]])
        voice_file = reference(line["speaker"], folder)
        voice_wave, _ = librosa.load(voice_file, sr=16000)
        voice = model.ve.embeds_from_wavs([voice_wave], sample_rate=16000, as_spk=True)
        written = ACTING["written"].get(text, text)
        torch.manual_seed(int(name[-6:], 16))
        begun, count = time.time(), 0
        for step, (more, pace) in enumerate(STEPS):
            wave = model.generate(f"{written} {written}" if again else written, audio_prompt_path=voice_file,
                exaggeration=max(0.25, force + more), cfg_weight=pace, temperature=0.85).squeeze(0).cpu().numpy()
            pieces = halves(wave, model.sr) if again else [wave]
            if again and step in (0, 3):
                pieces.append(model.generate(written, audio_prompt_path=voice_file, exaggeration=max(0.25, force + more),
                    cfg_weight=pace, temperature=0.8).squeeze(0).cpu().numpy())
            for piece in pieces:
                if len(piece) < model.sr // 8:
                    continue
                file = f"{name}-{count:02d}.wav"
                soundfile.write(folder / file, piece, model.sr)
                notes.append(dict(file=file, asset_name=name, force=round(force + more, 2), likeness=likeness(piece, model.sr, voice)))
                count += 1
        (folder / f"notes-{part}.json").write_text(json.dumps(notes, indent=1))
        print(f"{line['speaker']} | {text[:50]} | {count} takes in {time.time() - begun:.0f} s", flush=True)


if __name__ == "__main__":
    main()
