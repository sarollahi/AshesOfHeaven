"""Put the chosen performances into the game's dialogue folder and write down where each came from.

  install_cast.py PICKS HEARD TAKES

PICKS is a list of {"asset_name", "file", "force"}; the files lie somewhere below TAKES. HEARD holds the takes the user
listened to, named strong-NN-SPEAKER.wav after the lines of audition.json. Needs ffmpeg only.

Silence is cut off both ends and every line gets one gain and no compressor, so that what rises and falls inside
a line stays. A shout is left a little louder than the rest and a quiet line a little quieter.
"""
import array
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import wave

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUTPUT = ROOT / "Content/Ashes/Audio/Dialogue"
MANIFEST = ROOT / "Docs/DialogueVoices.json"
PERFORMER = "Chatterbox (MIT), acting in the voice above"
RATE = 48000


def decode(path: Path) -> array.array:
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"], check=True, capture_output=True).stdout
    return array.array("h", raw)


def loud_parts(samples: array.array) -> list:
    """The stretches that can be heard, as [first, last) in steps of ten milliseconds."""
    step = RATE // 100
    power = [max(1.0, sum(s * s for s in samples[k:k + step]) / step) ** 0.5 for k in range(0, len(samples) - step + 1, step)]
    limit = max(power) * 0.018
    parts = []
    for index, value in enumerate(power):
        if value < limit:
            continue
        if parts and index - parts[-1][1] <= 2:
            parts[-1][1] = index + 1
        else:
            parts.append([index, index + 1])
    return parts


def trim(samples: array.array, name: str) -> array.array:
    parts = loud_parts(samples)
    # A breath or a click that stands alone after the last word is not part of the line.
    while len(parts) > 1 and parts[-1][0] - parts[-2][1] >= 25 and parts[-1][1] - parts[-1][0] <= 14:
        print("cut a stray sound off", name, parts[-1])
        parts.pop()
    step = RATE // 100
    first, last = max(0, parts[0][0] - 3) * step, min(len(samples), (parts[-1][1] + 12) * step)
    out = array.array("h", samples[first:last])
    fade = min(len(out) // 4, RATE // 20)
    for k in range(fade):
        out[-1 - k] = int(out[-1 - k] * k / fade)
    return out


def write(path: Path, samples: array.array) -> None:
    with wave.open(str(path), "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(samples.tobytes())


def loudness(path: Path) -> float:
    told = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", str(path), "-af", "apad=pad_dur=1,ebur128", "-f", "null", "-"], capture_output=True, text=True).stderr
    return float(re.findall(r"I:\s+(-?[\d.]+) LUFS", told)[-1])


def install(source: Path, name: str, force: float) -> float:
    target = -19.0 + (1.5 if force >= 1.1 else -1.5 if force <= 0.6 else 0.0)
    with tempfile.TemporaryDirectory() as folder:
        cut = Path(folder) / "cut.wav"
        write(cut, trim(decode(source), name))
        gain = target - loudness(cut)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(cut), "-af", f"volume={gain:.2f}dB,aresample=192000,alimiter=limit=0.78:level=disabled:attack=2:release=60,aresample={RATE}",
                        "-ac", "1", "-ar", str(RATE), "-c:a", "pcm_s16le", str(OUTPUT / (name + ".wav"))], check=True)
    with wave.open(str(OUTPUT / (name + ".wav")), "rb") as made:
        return made.getnframes() / RATE


def main() -> None:
    picks, heard, takes = json.loads(Path(sys.argv[1]).read_text()), Path(sys.argv[2]), Path(sys.argv[3])
    manifest = json.loads(MANIFEST.read_text())
    acting = json.loads((HERE / "acting.json").read_text())
    lines = {line["asset_name"]: line for line in manifest["lines"]}
    files = {path.name: path for path in takes.rglob("*.wav")}
    work = [(files[pick["file"]], pick["asset_name"], pick["force"]) for pick in picks]
    for number, line in enumerate(json.loads((HERE / "audition.json").read_text())["lines"]):
        if line["text"] in acting["approved"]:
            name = next(n for n, x in lines.items() if (x["speaker"], x["text"]) == (line["speaker"], line["text"]))
            work.append((heard / f"strong-{number:02d}-{line['speaker']}.wav", name, 0.9))
    with ThreadPoolExecutor(4) as pool:
        lengths = list(pool.map(lambda job: install(*job), work))
    for (source, name, force), length in zip(work, lengths):
        line = lines[name]
        before = line["duration"]
        line["duration"] = length
        line["performed_by"] = PERFORMER
        line["force"] = force
        print(f"{line['speaker'][:8]:8s} {line['text'][:48]:48s} {before:5.2f} -> {line['duration']:5.2f} s", flush=True)
    left = [f"{x['speaker']}: {x['text']}" for x in manifest["lines"] if "performed_by" not in x]
    print(len(work), "lines installed; as before:", left)
    MANIFEST.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
