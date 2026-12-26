# Chapter One voices

Chapter One has 80 unique spoken lines across nine synthetic English character voices.
The adult cast was designed with Qwen3 VoiceDesign; Chatterbox (MIT) acts every line in those voices.
The child uses the user-approved **Ana Subtle** take: Microsoft `en-US-AnaNeural`,
rate -10%, pitch -8 Hz. The exact audition is preserved in
`SourceAudio/Dialogue/Child_Ana_Subtle.mp3` and decoded to mono 48 kHz PCM for Unreal.
This is an approved vocal sound, not a verified speaker age. Subtitles remain available.

The user heard three samples on 2026-12-26 and chose the third: the same cast, spoken with strong
feeling. All 79 adult lines were performed again that way. The child kept the approved take.
Audio coverage tests verify wiring, not acting quality.

| Role | Casting direction |
| --- | --- |
| Child | Approved Ana Subtle girl voice, slightly lowered pitch |
| Lucian | Worn male baritone, restrained grief and dry warmth |
| Maya | Grounded female voice, banter developing into horrified pleading |
| Sael | Mature British male bass, controlled authority and moral burden |
| Ivo | Warm northern English male, relieved humor and growing alarm |
| Other Lucian | Lucian-like male baritone, intimate accusation and haunted certainty |
| Nysa | Soft young adult female, aching recognition |
| Civilian | Elderly woman, hushed shock and trembling realization |
| Station announcement | Calm recorded female British public-address voice |

These are AI-generated performances, not human actor recordings, and no real person's voice was
cloned: Chatterbox is given the designed voice of each character and a performance of the same line to
follow. Two takes of the same line are never the same.

## Runtime

The game plays normal SoundWaves, offline; it never loads speech models or API credentials.
WAVs and imported assets live in Content/Ashes/Audio/Dialogue. They are mono 48 kHz / 16-bit
PCM. Every adult line gets one gain and no compressor, so what rises and falls inside it stays; a shout
is a little louder than the rest and a quiet line a little quieter.
The approved child preserves the audition level and uses the synthesis pitch setting above;
no radio filter or echo is baked in.
Assets play once, load inline, and route through SM_Dialogue. Existing ambience ducking applies.

Docs/DialogueVoices.json records exact text, model, direction, seed, scene, asset path and
duration. JSON stays outside Content because Unreal otherwise opens DataTable import dialogs.
The canonical narrative resolves clips using MD5 of UTF-8 speaker + newline + text. Text edits
require new takes. Subtitle timing uses the longer of authored duration and recording plus
0.15 seconds; the finale hold uses those same durations. /Game/Ashes is already always cooked.

## Perform a line again

Nothing of this runs on the player's computer or in the game build. The workflow
`.github/workflows/voice-takes.yml` does the speaking on GitHub, because the models need more memory
than a small computer has.

1. `Scripts/voices/acting.json` says for every line how it is meant and how strong. Change it and push;
   only the voice workflow starts. `speak_cast.py` speaks several takes of each line and
   `choose_cast.py` throws out those with missing or wrong words.
2. Download its takes, listen, and put the chosen ones into the game:
   `python3 Scripts/voices/install_cast.py PICKS HEARD TAKES`. It needs ffmpeg, cuts silence and
   writes `Docs/DialogueVoices.json`.
3. `python3 Scripts/GenerateDialogueVoices.py --check` and `AshesOfHeaven.LevelOne.DialogueVoiceCoverage`
   must pass. The Linux build imports changed recordings itself: `Scripts/voices/recordings.py` prints
   "stale" while the sound assets are older than the recordings. Store the assets from the artifact
   `authored-assets` and run `recordings.py --stored`.

`Scripts/GenerateDialogueVoices.py` holds the cast, the scenes and the first performances (Qwen3 on an
Apple Silicon computer). `SourceAudio/Dialogue/Child_Ana_Subtle.mp3` is the approved child; its SHA-256
is in the manifest. Keep it under version control.

Models: [Qwen3-TTS VoiceDesign](https://huggingface.co/mlx-community/Qwen3-TTS-12Hz-1.7B-VoiceDesign-8bit),
[Chatterbox](https://huggingface.co/ResembleAI/chatterbox).
