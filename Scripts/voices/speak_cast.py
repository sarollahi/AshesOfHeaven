"""Speak the lines of Chapter One in the voices the user chose, several takes of each.

  speak_cast.py OUTPUT PART PARTS

Qwen3 VoiceDesign (Apache-2.0) makes the voice from the words in directions.json and follows the acting
direction of the line. Lines that the user chose by ear or that are in the game already are not made again. It runs on a plain processor
and changes nothing in the game; judge_cast.py measures the takes.
"""
import hashlib
import json
from pathlib import Path
import sys
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PLAY = json.loads((HERE / "directions.json").read_text())
KNOWN = {(x["speaker"], x["text"]): x for x in json.loads((ROOT / "Docs/DialogueVoices.json").read_text())["lines"]}
BATCHES, TAKES = 3, 4
TOKENS_PER_SECOND = 12.5


def known(line: dict) -> dict:
    """The line in the game: its asset and how long it is, or about how long it will be."""
    key = (line["speaker"] + "\n" + line["text"]).encode()
    guess = dict(asset_name="SW_" + line["speaker"].replace(" ", "_") + "_" + hashlib.md5(key).hexdigest(), duration=len(line.get("written", line["text"])) / 12)
    return KNOWN.get((line["speaker"], line["text"]), guess)


def lines_of(part: int, parts: int) -> list:
    """The lines this machine speaks, shared out by length so that all machines finish together."""
    groups = {}
    for line in PLAY["lines"]:
        if "heard" in line or "inside" in line or ("take" in known(line) and not line.get("again")):
            continue
        # Speakers nobody has heard yet are measured against their own first line, so theirs stay together.
        whole = line["speaker"] in PLAY["level"]
        groups.setdefault(line["speaker"] if whole else line["speaker"] + line["text"], []).append(line)
    cost = {key: sum(known(x)["duration"] + 0.8 for x in group) for key, group in groups.items()}
    load, mine = [0.0] * parts, []
    for key in sorted(groups, key=lambda k: (-cost[k], k)):
        least = load.index(min(load))
        load[least] += cost[key]
        if least == part:
            mine += groups[key]
    return mine


def direction(line: dict) -> str:
    words = [PLAY["cast"][line["speaker"]], line["acting"]]
    return " ".join(words if line["speaker"] in PLAY["plain"] else words + [PLAY["usual"]])


def main() -> None:
    part, parts = int(sys.argv[2]), int(sys.argv[3])
    if not lines_of(part, parts):
        print("nothing to speak")
        return
    import soundfile
    import torch
    from qwen_tts import Qwen3TTSModel
    folder = Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    started = time.time()
    model = Qwen3TTSModel.from_pretrained("Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign",
        revision="5ecdb67327fd37bb2e042aab12ff7391903235d3", device_map="cpu", dtype=torch.float32)
    print(f"model ready after {time.time() - started:.0f} s", flush=True)
    for line in lines_of(part, parts):
        game = known(line)
        name, begun, lengths = game["asset_name"], time.time(), []
        for batch in range(BATCHES):
            torch.manual_seed((int(name[-6:], 16) + 7919 * batch) % 2**31)
            # A take that does not find its end would run for minutes and take the whole batch with it.
            waves, rate = model.generate_voice_design(text=[line.get("written", line["text"])] * TAKES, language=["English"] * TAKES,
                instruct=[direction(line)] * TAKES, max_new_tokens=int(TOKENS_PER_SECOND * (game["duration"] * 2.0 + 2.5)), temperature=0.95)
            for take, wave in enumerate(waves):
                soundfile.write(folder / f"{name}-{batch * TAKES + take:02d}.wav", wave, rate)
                lengths.append(round(len(wave) / rate, 1))
        print(f"{line['speaker']} | {line['text'][:44]} | {lengths} s in {time.time() - begun:.0f} s", flush=True)


if __name__ == "__main__":
    main()
