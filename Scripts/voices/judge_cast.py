"""Measure the takes that speak_cast.py made and propose one for every line.

  judge_cast.py TAKES OUTPUT PART PARTS

A take has to say the right words and sound like its character: like the recordings the user heard and chose, in
Scripts/voices/heard. Among those the one with the most movement in pitch and loudness wins. The voice designer
invents the voice anew for every take, so the three best takes are also given the character's heard voice with
Chatterbox voice conversion (MIT), which keeps the performance. The numbers only sort takes; ears decide.
"""
import difflib
import json
from pathlib import Path
import re
import sys

import librosa
import numpy
import soundfile

from speak_cast import HERE, PLAY, known, lines_of

RATE = 24000
NUMBERS = {"3": "three", "4": "four", "7": "seven", "17": "seventeen", "42": "forty two", "8": "eight", "47": "four seven", "11": "eleven", "9": "nine", "emp": "e m p"}


def words(text: str) -> str:
    plain = re.sub(r"[^a-z0-9 ]", "", re.sub(r"[-—]", " ", re.sub(r"(?<=\b[a-z])\.(?=[a-z]\b)", " ", text.lower()))).split()
    return " ".join(NUMBERS.get(w, w) for w in plain)


def movement(wave) -> dict:
    pitch, voiced, _ = librosa.pyin(wave, fmin=55, fmax=700, sr=RATE)
    heard = pitch[voiced & numpy.isfinite(pitch)]
    loud = librosa.amplitude_to_db(librosa.feature.rms(y=wave)[0], ref=1.0)
    speaking = loud[loud > loud.max() - 35]
    if len(heard) < 6:
        return dict(middle=0.0, pitch=0.0, loudness=float(numpy.std(speaking)))
    tones = 12 * numpy.log2(heard / 55.0)
    return dict(middle=float(numpy.median(tones)), pitch=float(numpy.percentile(tones, 92) - numpy.percentile(tones, 8)), loudness=float(numpy.std(speaking)))


def main() -> None:
    if not lines_of(int(sys.argv[3]), int(sys.argv[4])):
        print("nothing to measure")
        return
    from chatterbox.models.voice_encoder import VoiceEncoder
    from chatterbox.vc import ChatterboxVC
    from faster_whisper import WhisperModel
    from huggingface_hub import hf_hub_download
    from safetensors.torch import load_file
    takes, output, part, parts = Path(sys.argv[1]), Path(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
    output.mkdir(parents=True, exist_ok=True)
    encoder = VoiceEncoder()
    encoder.load_state_dict(load_file(hf_hub_download("ResembleAI/chatterbox", "ve.safetensors")))
    encoder.eval()
    ears = WhisperModel("small.en", device="cpu", compute_type="int8", cpu_threads=4)
    converter = ChatterboxVC.from_pretrained("cpu")

    def load(path):
        return librosa.effects.trim(librosa.load(path, sr=RATE, mono=True)[0], top_db=42)[0]

    def print_of(wave):
        return encoder.embeds_from_wavs([librosa.resample(wave, orig_sr=RATE, target_sr=16000)], sample_rate=16000, as_spk=True)

    def measure(wave, line, voice) -> dict:
        quiet = numpy.zeros(RATE // 3, dtype=numpy.float32)
        heard = " ".join(s.text for s in ears.transcribe(librosa.resample(numpy.concatenate([quiet, wave, quiet]), orig_sr=RATE, target_sr=16000),
            language="en", beam_size=5, condition_on_previous_text=False)[0]).strip()
        match = difflib.SequenceMatcher(None, words(line.get("written", line["text"])), words(heard)).ratio()
        return dict(movement(wave), seconds=len(wave) / RATE, heard=heard, match=match, likeness=float(numpy.dot(print_of(wave), voice)) if voice is not None else 1.0)

    chosen = {}
    for speaker, file in sorted({(x["speaker"], x["heard"]) for x in PLAY["lines"] if "heard" in x}):
        chosen.setdefault(speaker, []).append(load(HERE / "heard" / file))
    voices = {}
    for speaker, waves in chosen.items():
        waves.sort(key=lambda w: -len(w))
        prints = [print_of(w) for w in waves]
        middle = numpy.mean(prints, axis=0)
        voices[speaker] = middle / numpy.linalg.norm(middle)
        soundfile.write(output / f"voice-{speaker}.wav", numpy.concatenate([numpy.concatenate([w, numpy.zeros(RATE // 5, dtype=numpy.float32)]) for w in waves]), RATE)
        if part == 0:
            print(speaker, "heard lines among themselves:", [[round(float(numpy.dot(a, b)), 2) for b in prints] for a in prints], flush=True)

    report = []
    for line in sorted(lines_of(part, parts), key=lambda x: -len(x["text"])):
        speaker = PLAY["same_voice"].get(line["speaker"], line["speaker"])
        game = known(line)
        found = []
        for path in sorted(takes.glob(game["asset_name"] + "-*.wav")):
            wave = load(path)
            if len(wave) >= RATE // 8:
                found.append(dict(measure(wave, line, voices.get(speaker)), file=path.name, wave=wave))
        good = [x for x in found if x["match"] >= 0.92 and x["seconds"] <= game["duration"] * 2.0 + 1.5] or sorted(found, key=lambda x: -x["match"])[:2]
        middle = float(numpy.median([x["middle"] for x in good]))
        lively = 0.2 if line["speaker"] in PLAY["level"] else 1.0
        for x in found:
            x["score"] = lively * (min(x["pitch"], 20.0) + x["loudness"]) - 0.8 * max(0.0, abs(x["middle"] - middle) - 3.0) + 40 * x["likeness"]
        best = sorted(good, key=lambda x: -x["score"])[:3]
        entry = dict(asset_name=game["asset_name"], speaker=line["speaker"], text=line["text"], best=[], takes=[{k: v for k, v in x.items() if k != "wave"} for x in found])
        for x in best:
            soundfile.write(output / x["file"], x["wave"], RATE)
            made = dict(raw=x["file"], score=x["score"])
            if speaker in voices:
                wave = converter.generate(str(output / x["file"]), target_voice_path=str(output / f"voice-{speaker}.wav")).squeeze(0).cpu().numpy()
                made["kept"] = dict(measure(wave, line, voices[speaker]), file="kept-" + x["file"])
                soundfile.write(output / made["kept"]["file"], wave, RATE)
            entry["best"].append(made)
        if speaker not in voices and best:
            voices[speaker] = print_of(best[0]["wave"])
            soundfile.write(output / f"voice-{speaker}.wav", best[0]["wave"], RATE)
        report.append(entry)
        (output / f"report-{part}.json").write_text(json.dumps(report, indent=1))
        x = best[0] if best else dict(seconds=0, pitch=0, likeness=0, match=0, heard="NOTHING")
        print(f"{line['speaker'][:8]:8s} {line['text'][:40]:40s} {len(good):2d} good {x['seconds']:4.1f} s pitch {x['pitch']:4.1f} alike {x['likeness']:.2f} -> {entry['best'][0].get('kept', {}).get('likeness', 0) if best else 0:.2f} match {x['match']:.2f} {x['heard'][:40]}", flush=True)


if __name__ == "__main__":
    main()
