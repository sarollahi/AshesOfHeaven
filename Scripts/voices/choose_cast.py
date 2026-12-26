"""Pick one take of every line that speak_cast.py made.

  choose_cast.py TAKES OUTPUT

A take has to say the right words, sound like its character and not run on. Among those the one with the most
movement in pitch and loudness wins, or for level lines the one nearest the character's middle.
"""
import difflib
import json
from pathlib import Path
import sys

import librosa
import numpy
import soundfile

from choose_takes import RATE, ROOT, movement, words

NUMBERS = {"3": "three", "4": "four", "7": "seven", "17": "seventeen", "emp": "e m p"}


def said(text: str) -> list:
    return " ".join(NUMBERS.get(w, w) for w in words(text)).split()


def main() -> None:
    takes, output = Path(sys.argv[1]), Path(sys.argv[2])
    output.mkdir(parents=True, exist_ok=True)
    from faster_whisper import WhisperModel
    ears = WhisperModel("small.en", device="cpu", compute_type="int8", cpu_threads=4)
    lines = {x["asset_name"]: x for x in json.loads((ROOT / "Docs/DialogueVoices.json").read_text())["lines"]}
    notes = [n | {"path": p.parent / n["file"]} for p in takes.rglob("notes-*.json") for n in json.loads(p.read_text())]
    report = []
    for name in sorted({n["asset_name"] for n in notes}, key=list(lines).index):
        line, found = lines[name], []
        for note in (n for n in notes if n["asset_name"] == name):
            wave, _ = librosa.load(note["path"], sr=RATE, mono=True)
            wave = librosa.effects.trim(wave, top_db=38)[0]
            if len(wave) < RATE // 8:
                continue
            quiet = numpy.zeros(RATE // 3, dtype=numpy.float32)
            heard = " ".join(s.text for s in ears.transcribe(librosa.resample(numpy.concatenate([quiet, wave, quiet]), orig_sr=RATE, target_sr=16000),
                language="en", beam_size=5, condition_on_previous_text=False)[0]).strip()
            match = difflib.SequenceMatcher(None, " ".join(said(line["text"])), " ".join(said(heard))).ratio()
            found.append(dict(movement(wave), file=note["file"], force=note["force"], likeness=note["likeness"], seconds=len(wave) / RATE, heard=heard, match=match, wave=wave))
        good = [x for x in found if x["match"] >= 0.92 and x["seconds"] <= line["duration"] * 1.9 + 0.8]
        entry = dict(asset_name=name, speaker=line["speaker"], text=line["text"], was=line["duration"], takes=[{k: v for k, v in x.items() if k != "wave"} for x in found])
        if good:
            likeness = max(x["likeness"] for x in good)
            alike = [x for x in good if x["likeness"] >= likeness - 0.08]
            middle = numpy.median([x["middle"] for x in alike])
            lively = 0.25 if line["speaker"] == "STATION ANNOUNCEMENT" else 1.0
            best = max(alike, key=lambda x: lively * (min(x["pitch"], 20.0) + x["loudness"]) - 0.8 * max(0.0, abs(x["middle"] - middle) - 2.0) + 25 * x["likeness"])
            soundfile.write(output / (name + ".wav"), best["wave"], RATE)
            entry["chosen"] = best["file"]
            print(f"{line['speaker'][:8]:8s} {line['text'][:42]:42s} {best['seconds']:4.1f} s (was {line['duration']:4.1f})  pitch {best['pitch']:4.1f}  alike {best['likeness']:.2f}  heard {best['heard'][:44]}", flush=True)
        else:
            print(f"NONE     {line['text'][:42]:42s} {[(round(x['match'], 2), x['heard'][:20]) for x in found]}", flush=True)
        report.append(entry)
    (output / "report.json").write_text(json.dumps(report, indent=1))


if __name__ == "__main__":
    main()
