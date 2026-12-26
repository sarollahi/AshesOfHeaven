"""Put the chosen performances into the game's dialogue folder and write down where each came from.

  install_cast.py PICKS TAKES

PICKS is a list of {"asset_name", "file"} and, for a line that is cut out of a longer take, "from" and "to" in seconds; the
files lie somewhere below TAKES. The lines the user heard and chose come from Scripts/voices/heard. Lines that are new in
the game's text are added to the manifest. Needs ffmpeg only.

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
sys.path.insert(0, str(HERE.parent))
from GenerateDialogueVoices import collect_lines, collect_story  # noqa: E402

MANIFEST = ROOT / "Docs/DialogueVoices.json"
PERFORMER = "Qwen3 VoiceDesign (Apache-2.0), Scripts/voices/directions.json"
KEPT = PERFORMER + ", voice kept with Chatterbox (MIT)"
VOLUME = {"loud": 1.5, "quiet": -1.5}
RATE = 48000


def decode(path: Path, begin: float = 0.0, end: float = 0.0) -> array.array:
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"], check=True, capture_output=True).stdout
    return array.array("h", raw)[int(begin * RATE):int(end * RATE) if end else None]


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


def install(source: Path, name: str, volume: str, begin: float, end: float) -> float:
    target = -19.0 + VOLUME.get(volume, 0.0)
    with tempfile.TemporaryDirectory() as folder:
        cut = Path(folder) / "cut.wav"
        write(cut, trim(decode(source, begin, end), name))
        gain = target - loudness(cut)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(cut), "-af", f"volume={gain:.2f}dB,aresample=192000,alimiter=limit=0.78:level=disabled:attack=2:release=60,aresample={RATE}",
                        "-ac", "1", "-ar", str(RATE), "-c:a", "pcm_s16le", str(OUTPUT / (name + ".wav"))], check=True)
    with wave.open(str(OUTPUT / (name + ".wav")), "rb") as made:
        return made.getnframes() / RATE


def main() -> None:
    picks, takes = json.loads(Path(sys.argv[1]).read_text()), Path(sys.argv[2])
    manifest = json.loads(MANIFEST.read_text())
    play = {(x["speaker"], x["text"]): x for x in json.loads((HERE / "directions.json").read_text())["lines"]}
    there = {line["asset_name"] for line in manifest["lines"]}
    manifest["lines"] += [dict(line, duration=0.0) for line in collect_lines() + collect_story() if line["asset_name"] not in there]
    lines = {line["asset_name"]: line for line in manifest["lines"]}
    files = {path.name: path for path in takes.rglob("*.wav")}
    sources = {pick["asset_name"]: (files[pick["file"]], pick.get("from", 0.0), pick.get("to", 0.0)) for pick in picks}
    for name, line in lines.items():
        how = play.get((line["speaker"], line["text"]), {})
        if "heard" in how and line.get("take") != how["heard"]:
            sources[name] = (HERE / "heard" / how["heard"], how.get("from", 0.0), how.get("to", 0.0))
    work = [(source, name, play[lines[name]["speaker"], lines[name]["text"]].get("volume", ""), begin, end) for name, (source, begin, end) in sources.items()]
    with ThreadPoolExecutor(4) as pool:
        lengths = list(pool.map(lambda job: install(*job), work))
    for (source, name, *_), length in zip(work, lengths):
        line = lines[name]
        before = line["duration"]
        line["duration"] = length
        line["performed_by"] = KEPT if source.name.startswith("kept-") else PERFORMER
        line["take"] = source.name
        line.pop("force", None)
        print(f"{line['speaker'][:8]:8s} {line['text'][:48]:48s} {before:5.2f} -> {line['duration']:5.2f} s", flush=True)
    print(len(work), "lines installed; without a recording:", [f"{x['speaker']}: {x['text']}" for x in manifest["lines"] if not x["duration"]])
    MANIFEST.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
