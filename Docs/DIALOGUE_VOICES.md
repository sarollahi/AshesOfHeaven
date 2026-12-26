# Chapter One voices

Chapter One has 80 unique spoken lines across nine synthetic English character voices, and a narrator who
reads the 16 lines of the opening story.
The adult cast is designed and played with Qwen3 VoiceDesign (Apache-2.0): a description makes the voice,
an acting direction for each line makes the performance.
The child uses the user-approved **Ana Subtle** take: Microsoft `en-US-AnaNeural`,
rate -10%, pitch -8 Hz. The exact audition is preserved in
`SourceAudio/Dialogue/Child_Ana_Subtle.mp3` and decoded to mono 48 kHz PCM for Unreal.
This is an approved vocal sound, not a verified speaker age. Subtitles remain available.

The user heard three samples on 2026-12-26 and chose the second: newly designed voices that act. The 12
recordings of that sample that belong to the chapter are in the game exactly as they were heard
(`Scripts/voices/heard`), and all other adult lines were made the same way. So is the narrator: the user asked
for her the same day, and her first three sentences are the ones from the sample. The child kept the approved take.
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
| Narrator | Woman in her forties, warm, low and slightly smoky, telling a story she lived through |
| Station announcement | Calm recorded female British public-address voice |

These are AI-generated performances, not human actor recordings, and no real person's voice was cloned.
The voice designer invents a voice anew for every take. So the takes of a line are measured against the
recordings the user heard, and where none is close enough, Chatterbox (MIT) gives the take the
character's heard voice and keeps the performance. The manifest says for which lines (`performed_by`).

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

1. `Scripts/voices/directions.json` says who has which voice and how every line is played. Change it and
   push; only the voice workflow starts. `speak_cast.py` speaks twelve takes of each line and
   `judge_cast.py` throws out those with missing or wrong words, measures the rest and keeps the three best.
   Only lines without a take in the game are made; `"again": true` asks for one more round.
2. Download the takes, listen, and put the chosen ones into the game:
   `python3 Scripts/voices/install_cast.py PICKS TAKES`. It needs ffmpeg, cuts silence and
   writes `Docs/DialogueVoices.json`.
3. `python3 Scripts/GenerateDialogueVoices.py --check` and `AshesOfHeaven.LevelOne.DialogueVoiceCoverage`
   must pass. The Linux build imports changed recordings itself: `Scripts/voices/recordings.py` prints
   "stale" while the sound assets are older than the recordings. Store the assets from the artifact
   `authored-assets` and run `recordings.py --stored`.

`Scripts/GenerateDialogueVoices.py` holds the cast, the scenes and the first performances (Qwen3 on an
Apple Silicon computer). `SourceAudio/Dialogue/Child_Ana_Subtle.mp3` is the approved child; its SHA-256
is in the manifest. Keep it under version control.

Models: [Qwen3-TTS VoiceDesign](https://huggingface.co/Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign),
[Chatterbox](https://huggingface.co/ResembleAI/chatterbox).
