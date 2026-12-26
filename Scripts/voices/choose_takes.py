"""Pick the best take of every audition line and join them into one file to listen to.

  choose_takes.py TAKES OUTPUT

A take must say the right words and stay near the character's own pitch. Among those the one with the most
movement in pitch and loudness wins. The numbers only sort takes; whether the acting is good is for ears.
"""
import difflib
import json
from pathlib import Path
import re
import subprocess
import sys

import librosa
import numpy
import soundfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
RATE = 24000


def movement(wave) -> dict:
    pitch, voiced, _ = librosa.pyin(wave, fmin=55, fmax=700, sr=RATE)
    heard = pitch[voiced & numpy.isfinite(pitch)]
    loud = librosa.amplitude_to_db(librosa.feature.rms(y=wave)[0], ref=1.0)
    speaking = loud[loud > loud.max() - 35]
    if len(heard) < 6:
        return dict(middle=0.0, pitch=0.0, loudness=float(numpy.std(speaking)))
    tones = 12 * numpy.log2(heard / 55.0)
    return dict(middle=float(numpy.median(tones)), pitch=float(numpy.percentile(tones, 92) - numpy.percentile(tones, 8)), loudness=float(numpy.std(speaking)))


def words(text: str) -> list:
    return re.sub(r"[^a-z0-9 ]", "", text.lower().replace("-", " ")).split()


def main() -> None:
    takes, output = Path(sys.argv[1]), Path(sys.argv[2])
    output.mkdir(parents=True, exist_ok=True)
    from faster_whisper import WhisperModel
    ears = WhisperModel("small.en", device="cpu", compute_type="int8")
    lines = json.loads((HERE / "audition.json").read_text())["lines"]
    present = {(x["speaker"], x["text"]): x["asset_name"] for x in json.loads((ROOT / "Docs/DialogueVoices.json").read_text())["lines"]}

    def load(path):
        wave, _ = librosa.load(path, sr=RATE, mono=True)
        return librosa.effects.trim(wave, top_db=42)[0]

    report, joined = [], {}
    for index, line in enumerate(lines):
        entry = dict(speaker=line["speaker"], text=line["text"], ways={})
        name = present.get((line["speaker"], line["text"]))
        now = load(ROOT / "Content/Ashes/Audio/Dialogue" / (name + ".wav")) if name else None
        if now is not None:
            entry["ways"]["now"] = movement(now)
            joined.setdefault("now", []).append(now)
        for way in ("design", "strong"):
            found = []
            for path in sorted(takes.rglob(f"{way}-{index:02d}-*.wav")):
                wave = load(path)
                if len(wave) < RATE // 5:
                    continue
                heard = " ".join(s.text for s in ears.transcribe(librosa.resample(wave, orig_sr=RATE, target_sr=16000), language="en", beam_size=5)[0])
                match = difflib.SequenceMatcher(None, words(line["text"]), words(heard)).ratio()
                found.append(dict(movement(wave), file=path.name, seconds=len(wave) / RATE, heard=heard.strip(), match=match, wave=wave))
            if not found:
                continue
            best = max(x["match"] for x in found)
            middle = numpy.median([x["middle"] for x in found])
            chosen = max((x for x in found if x["match"] >= best - 0.05), key=lambda x: x["pitch"] + x["loudness"] - 0.7 * max(0.0, abs(x["middle"] - middle) - 2.0))
            joined.setdefault(way, []).append(chosen["wave"])
            soundfile.write(output / f"{way}-{index:02d}-{line['speaker']}.wav", chosen["wave"], RATE)
            entry["ways"][way] = {k: v for k, v in chosen.items() if k != "wave"}
            entry.setdefault("takes", []).extend({k: v for k, v in x.items() if k != "wave"} for x in found)
        report.append(entry)
        print(line["speaker"], "|", line["text"][:44])
        for way, x in entry["ways"].items():
            print(f"   {way:7s} pitch {x['pitch']:5.1f} semitones  loudness {x['loudness']:4.1f} dB  {x.get('match', 1):.2f}  {x.get('heard', '')[:60]}")
    (output / "report.json").write_text(json.dumps(report, indent=1))

    for way, parts in joined.items():
        # Every line is brought to one level by its loudest part, so that quiet lines stay quieter inside.
        level = []
        for wave in parts:
            level += [wave * (0.7 / max(1e-4, float(numpy.abs(wave).max()))), numpy.zeros(int(RATE * 0.7))]
        soundfile.write(output / f"all-{way}.wav", numpy.concatenate(level), RATE)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(output / f"all-{way}.wav"), "-b:a", "160k", str(output / f"all-{way}.mp3")], check=True)
        (output / f"all-{way}.wav").unlink()


if __name__ == "__main__":
    main()
