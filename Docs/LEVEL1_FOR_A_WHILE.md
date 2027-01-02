# Level One — FOR A WHILE

`FOR A WHILE` is the first campaign level of *Ashes of Heaven*. Its narrative and progression
contract is complete and covered end to end by automation; its presentation is authored for the
Erebus, Transit and Cathedral sections and still on the runtime primitive fallback for the
present-day epilogue. Lucian, Maya, Sael, Ivo, the survivor on Platform 02 and the people who are led
out have a face, hair and clothes of their own (`Scripts/people`); their faces blink, look and speak,
but nobody was filmed for them, and the music and production sound are not final. "Complete" here means the level can **progress
through the automated campaign contract** from the cold open to `ChapterComplete`, and still
report complete after a relaunch. It does not mean the level plays well, or that a human has
played it: movement, aiming, combat survivability, difficulty and controller feel are
`UNTESTED` (see `Docs/PLATFORM_MATRIX.md`), and it is not shippable art. It begins on Erebus during the opening attack and ends when Lucian authorizes the planetary failsafe, escapes the Cathedral, watches Erebus burn, and receives the impossible one-word Nysa transmission: `Lucian.`

The old `TenYearsLater` / `MayaScene` / `NysaTransmission` / `FleetDeparture` / `StarsDisappearing` enum values are retained only for save compatibility and later campaign migration. They are no longer Level One objectives.

## Opening story

A new game first tells the story so far, about eighty seconds long: Erebus as a colony, its defense
network falling silent, District Nine, Transit North, the four people the player will hear, and the
attack that leaves Lucian unconscious. It ends in black, where the cold open below begins.

- `Gameplay/Story/AHOpeningStory` holds the scenes, their words and the camera moves.
  `AHStoryPainter` draws them; `UAHOpeningStoryWidget` puts them on the screen; the player controller
  owns the camera, the sound and the hand-over (`PlayOpeningStory`, `CloseOpeningStory`).
- Erebus from orbit, the fleet and the colony by night are rendered pictures. `PaintErebus.py`,
  `RenderFleet.py` and `RenderColony.py` in `Scripts/art` make them in Blender, `Scripts/art/pictures`
  keeps them and `Scripts/AuthorStoryPictures.py` imports them to `/Game/Ashes/Story`. The game lays them
  on a net of points, so that a district can lose its light or the fire can run around the planet
  (`AHStoryShapes`). Place and size of the planet and the camera over the city stand in both.
- It plays after BEGIN EXPEDITION and NEW EXPEDITION, never on CONTINUE, and never in automation,
  autoplay, art captures or with `-NoFrontEnd`. Space, Enter, click, tap or gamepad A goes to the
  next scene; Escape, gamepad B or the corner that says so skips it.
- It says only what the mission briefing and the character notes already say. What the Veil does to
  people, the signal, the failsafe and Nysa stay out of it, and so does "seventeen minutes", which
  is Maya's line. `AshesOfHeaven.Story.OpeningScript` checks that.
- A narrator reads every line as it appears, word for word (`TickNarrator` in the player controller).
  She is nobody in the story and adds nothing to it. `AshesOfHeaven.Story.OpeningNarrator` checks that
  every line has its recording and that a scene leaves time for it; see `Docs/DIALOGUE_VOICES.md`.
- `UAHDialogueSubsystem::SetHeld` keeps the cold open waiting meanwhile and then speaks its first
  line from the beginning.
- `-MenuCapture=Opening` starts it directly and saves one picture per scene as `Opening_N.png`.

## Levels inside the chapter

The player sees the chapter as six levels. Each has a start, one goal and an end point, and starts
where the one before it ended.

| Level | Starts at stage | Ends at | Goal |
| --- | --- | --- | --- |
| 1 District Nine | OpeningBlack | the line, once the attack is beaten | Hold the defensive line so the survivors can get out |
| 2 Transit Station | TransitStation | Platform 02 | Go through the station and find out what the survivor has seen |
| 3 Open Battlefield | OpenBattlefield | the Manticore | Cross the battlefield and board Ivo's Manticore |
| 4 Cathedral Approach | CathedralApproach | the Cathedral doors | Reach the Cathedral and get inside |
| 5 The Cathedral | CathedralInterior | the failsafe terminal | Authorize the failsafe before the countdown ends |
| 6 Escape Route | Escape | the shelter | Get out with Maya before the Cathedral comes down |

- `Gameplay/Chapter/AHCampaignLevels` is the only place that knows the levels. They are read off the
  stages and objectives below, so saves, checkpoints and objectives are unchanged, and an old save
  continues in the level its stage belongs to.
- `UAHLevelWidget` announces a level with its goal and end point, reports it complete, and keeps a
  small level line under the objective. A time is only shown for a level that was played whole.
- The waypoint says LEVEL END when the current objective finishes the level. The field map marks
  where the level began and where it ends, and the pause menu and briefing repeat the goal.
- `AshesOfHeaven.Levels.*` checks that every stage and objective belongs to exactly one level, that
  each end can be walked to, and when the cards appear. The game logs `[Levels] begin` and
  `[Levels] complete`.

## Endings

Reaching the goal of a level is followed by a scene of about six seconds that shows it: the survivors
leave behind the line, the survivor's eye changes, the Manticore drives off, the Cathedral opens, the
failsafe is armed and the countdown stands still, Lucian and Maya reach the shelter. Dying has its own
scene.

- The six scenes are filmed in the level itself. `AHStoryShotScript.inl` says who stands where, how
  they move and look, how it is lit and what the camera does; `AAHStoryStage` puts it on, hides the
  fight and the player meanwhile, and gives everything back afterwards. The four people of the opening
  story are filmed the same way.
- `Gameplay/Story/AHEndScenes` holds their length, their one sentence and the fall; `AHEndScenePainter`
  draws the words and lays out the two pictures from orbit; `UAHEndSceneWidget` puts them on the screen; the
  player controller decides when.
- A level's scene starts 0.8 s after its last objective. The world is paused and the dialogue held
  meanwhile, so nothing shoots, counts down or speaks until the player is back. Space, Enter, Escape,
  click, tap or gamepad A goes on at once. The next level's card follows it.
- The last scene plays when Lucian is in the shelter. The finale is then spoken over Erebus burning,
  seen from the fleet. If the countdown runs out, the signal leaves the planet behind the headline.
- When the player dies, the camera falls to the free side and stays on the ground while the level goes
  on. After 5.2 s, or a key, the last checkpoint is opened, and the game goes on there directly
  instead of in the main menu.
- The sentences repeat what the goal, the briefing or the dialogue already said; they add no canon.
- They never play in automation, autoplay or art captures, for a level that was only loaded or jumped
  into, or with `-NoFrontEnd` unless `-EndScenes` is given. There the reload comes after 1.35 s.
- `-MenuCapture=Endings` plays all of them and saves `Ending_<level>_<number>.png`; `-EndingOnly=3`
  takes one level and `-EndingAt=0.2,0.5,0.8` other moments. `-MenuCapture=Opening -OpeningScene=5`
  does so for the opening. With `-StageFile=<file>` a finished game reads a changed copy of
  `AHStoryShotScript.inl`, so a scene can be set up without building again. The log says who stands
  behind something. `ChapterKillPlayer` dies.
- `AshesOfHeaven.Story.Ending*`, `AshesOfHeaven.Story.FilmedScenes`,
  `AshesOfHeaven.Story.ScenesAreFilmedInTheLevel` and `AshesOfHeaven.Story.DyingFallsToTheGround`
  check them.

## Runtime progression

1. `OpeningBlack` — black-screen cold open: CHILD `Did we win?` / LUCIAN `For a while.`
2. `ErebusOpening` — Maya rejoins Lucian; Sael orders Mourner Actual to the District Nine defensive line.
3. `OpeningBattle` — hold the line against the first Veil assault.
4. `TransitStation` — abandoned civilian transit station, broken evacuation announcements, Ivo radio banter.
5. `VeilRevelation` — a civilian says `It remembers us`; Maya realizes the Veil are converting people rather than simply invading.
6. `OpenBattlefield` — battlefield scale reveal and route toward the Manticore.
7. `ManticoreSection` — Ivo delivers Manticore Four-Seven and the Cathedral becomes the destination landmark.
8. `CathedralApproach` — the vehicle fails as the Cathedral responds to it.
9. `FailsafeOrder` — 08:42 until Erebus establishes an outbound carrier; Sael explains the signal and orders Planetary Failsafe.
10. `CathedralInterior` / `SaelTransmission` — the impossible duplicate Lucian appears and tells Lucian he has already seen him, just not yet.
11. `FailsafeTerminal` — casualty count `11,407,231`; Maya opposes the decision; Sael explains the interstellar risk; the player inspects and confirms the terminal.
12. `Escape` / `OtherLucian` — escape encounter, second silent Other Lucian sighting, Maya pulls Lucian forward.
13. `ErebusDestruction` — Erebus is destroyed, Sael reports containment, Nysa transmits `Lucian.`
14. `ChapterComplete` — Level One ends. No ten-years-later epilogue is entered from this level.

## Characters used by Level One

- **Lucian Vale** — playable character; restrained, competent, and increasingly burdened by the failsafe decision.
- **Maya Serrin** — squadmate / combat engineer / intelligence officer. Her dialogue is present from the opening route through the terminal and escape.
- **Admiral Sael Varek** — defense-fleet commander on radio. He is the source of the containment and failsafe order.
- **Ivo Ren** — Manticore pilot on radio, providing limited warmth and military banter before the Cathedral sequence.
- **Other Lucian** — impossible duplicate encountered inside the Cathedral and glimpsed again during escape.
- **Nysa** — unknown final transmission. Only one word is revealed in Level One.
- **Veil Pilgrim / Hound / Spider** — existing combat classes remain the core Level One enemies. The encounter architecture remains unchanged by this narrative pass.

## Environment contract

The existing authored zones remain authoritative:

- Erebus battlefield presentation level and authored Erebus mesh kit.
- Transit Station presentation layer.
- Open Battlefield / Manticore route.
- Cathedral Approach and Cathedral Interior presentation layer.
- Cathedral Escape route.

This change deliberately does **not** reintroduce visible greybox geometry or create a second environment pipeline.

## Unreal Engine material-only rule

All Level One environment and character-surface presentation must use Unreal Engine material assets (`UMaterialInterface`, Material, Material Instance, Material Instance Dynamic) already authored/cooked under `/Game/Ashes/...` or new Unreal-authored material assets created later.

Representative required material families are validated by automation:

- `MI_Concrete_Wet`
- `MI_HumanMetal_Dark`
- `MI_CathedralMatter_Dark`
- `MI_VeilObsidian_Black`
- `MI_EmissiveGlyph_Cyan`
- `MI_Erebus_BannerCloth`
- `MI_Erebus_BannerEmblem`
- `MI_Erebus_CathedralSilhouette`

Do not add a parallel runtime shader/material format, baked flat-color replacement, external renderer material system, or screenshot-derived surface treatment. Textures may feed Unreal materials, but the runtime surface authority is Unreal's material graph/material-instance pipeline.

## Narrative implementation

`AHLevelOneNarrative` owns the canonical dialogue text and stage-entry beats. `UAHDialogueSubsystem` resolves the legacy director sequence IDs through that canonical data and also starts one-shot stage-entry dialogue for stages that previously had no narrative sequence.

This avoids duplicating progression logic in a second director while letting the current Chapter One gameplay graph keep its tested triggers, encounters, checkpoints, Manticore, terminal, spatial recovery, HUD, and save integration.

Three rules keep that integration from failing silently:

- **Binding happens at `OnWorldBeginPlay`.** `UAHDialogueSubsystem` is a world subsystem and `UAHChapterSubsystem` lives on the game instance, which is not guaranteed to be attached when world subsystems initialize. `UWorld::BeginPlay` runs world-subsystem begin-play before any actor's `BeginPlay`, so the stage delegate is always bound before the director starts its first stage.
- **Stage-entry beats queue, they are never dropped.** A stage change that lands while a director sequence is talking is held in `PendingStageEntries` and played when the channel frees. A beat that is *already playing* when a director sequence preempts it is put back on the queue and resumes on the line it was cut off on, instead of being discarded unheard and never marked complete. The one-shot guard still prevents a replay.
- **A dialogue beat that finishes late never rewinds the chapter.** `AdvanceStageFromDialogue` only advances while the chapter is still on the stage that started the beat. `Ch01_Sael` used to call `StartStage(SaelTransmission)` unconditionally, so confirming the terminal during that beat dragged the chapter back out of `Escape` and every later trigger was rejected.
- **The destruction hold is derived, not hand-fitted.** `AHLevelOneNarrative::GetErebusDestructionHoldSeconds()` is the finale sequence's own length plus reading margin (7 s floor), and the director's `FinishDestructionSequence` timer uses it. If the finale started late because another sequence held the channel, `FinishDestructionSequence` waits for it (bounded at twice the hold) instead of completing the objective over the closing Nysa transmission.

## Objective completers

Every one of the 12 objectives needs something that can complete it, and
`AshesOfHeaven.LevelOne.ObjectiveCompleters` asserts it against the director's real spawned triggers.

The Cathedral doorway trigger `EnterCathedral` belongs to `FailsafeOrder`, not `CathedralApproach`. The director's `Tick` completes REACH THE CATHEDRAL APPROACH as soon as the player or the Manticore passes X=13700, several hundred units before the trigger box at X 14300-15100, so a trigger authored for `CathedralApproach` could only ever be overlapped once the chapter had already moved to `FailsafeOrder` — where `AAHChapterTrigger` rejects it. ACTIVATE PLANETARY FAILSAFE had no other completer, so the level could not be finished past the Cathedral ramp.

The stages completed by something other than a trigger are: `OpeningBattle` (encounter), `VeilRevelation` (dialogue completion), `ManticoreSection` (boarding), `CathedralApproach` (the X=13700 tick threshold), `FailsafeTerminal` (terminal confirmation) and `ErebusDestruction` (the destruction hold).

## Save migration

Level One now has 12 gameplay objectives. Save version 7 migrates any Level One state in `TenYearsLater` through `StarsDisappearing` to `ChapterComplete` rather than replaying those deprecated epilogue stages.

The migration is **not** version-gated. Gating it on `SaveVersion < 7` let a v7 write put the state straight back: `UAHCheckpointSubsystem::CaptureCheckpoint` stamps the checkpoint's own stage onto the saved chapter state, and `ChapterComplete`'s checkpoint (`Ch01_PresentDay`) carries `Stage=TenYearsLater`, so the boot after a migration restored into the removed epilogue with no objective and no way forward.

`CampaignProgress` divides by `AHChapterStateConstants::ObjectiveCount`, not the retired 17.

## Acceptance criteria

A Level One implementation is not considered complete unless all of these hold in a packaged Development build:

- cold open displays/plays `Did we win?` → `For a while.` with gameplay HUD hidden;
- Maya/Sael opening briefing plays after control returns;
- objective progression reaches the defensive line, Transit, battlefield, Manticore, Cathedral, terminal, escape, and destruction without contradictory objective/completion UI;
- failsafe countdown starts at 08:42;
- terminal displays casualty count `11,407,231` and requires inspect + confirmation before activation;
- Other Lucian dialogue occurs in the Cathedral and the second escape sighting does not deliver the old `No more time` line;
- the Erebus destruction sequence includes the Nysa `Lucian.` transmission before completion;
- final mission completion does not teleport into `TenYearsLater`;
- save/checkpoint restore cannot resurrect the removed post-Erebus Level One epilogue;
- required Unreal materials resolve in editor/commandlet automation;
- no visible Engine cube/checker material is used as normal runtime presentation;
- Mac packaged build and automated Level One narrative/progression/material tests pass before merge.

## Presentation and content gaps closed

- **The Other Lucian is on screen.** The first encounter (`CathedralInterior`) and the silent second sighting both spawn a `SpawnVisualCharacter` figure — no AI, no collision, so it cannot walk or fall out of frame. The second sighting used to be a `SpawnFriendly` soldier placed beside the escape route.
- **The destruction fade is applied.** `DestructionFadeAlpha` was computed every tick and read by nobody, so the ending was dialogue over an unchanged view. It now drives `SetManualCameraFade`, which darkens the scene render only, leaving the finale subtitles readable.
- **The terminal displays the count.** `CasualtyText` (`11,407,231`) is written into the authored `TerminalIntel` text block at `BeginPlay`, and `ConfirmationText` into `TerminalStatus` on confirmation. Both were unread properties; the screen showed the widget's placeholder.
- **Enemy bodies are project materials on both tiers.** The mobile visual payload pointed at `/Engine/BasicShapes/BasicShapeMaterial`, which the engine substitutes with a default material; it is now `MI_VeilObsidian_Black` (an instance, so the mobile bundle stays disjoint from the desktop one, which `AHEnemyAssetValidationCommandlet` requires).
- **`bChapterComplete` is derived from the stage,** not latched. A debug or `-ArtTarget` jump backwards used to leave it true, and `TickCountdown` refuses to run while it is set.
- **The countdown milestone delegate is gone.** Nothing in `Source` or `Content` ever bound it. The `[Phase3.2][Countdown] milestone` log remains.

## Lifecycle gaps closed

- **Completion is persisted, separately from the checkpoint.** `AAHChapterOneDirector::HandleMissionComplete` writes `UAHPlatformSaveSubsystem::MarkChapterComplete(Ch01)` into `UAHSaveGame::CompletedChapters`, a campaign-level field that is not part of `CombatState`. This matters because the checkpoint restore path legitimately rejects its own data - a stale transform, a schema change, a different map - and completion recorded only through `CaptureCheckpoint` went with it. `AAHChapterOneGameMode::BeginPlay` now applies completion over whatever the checkpoint said, and `RestoreCheckpointAfterSpawn` returns early on a completed chapter so the last mid-level capture (`Ch01_Escape`) cannot overwrite it. Finish the level, quit, relaunch: the save still says complete.
- **The 08:42 clock is a real deadline.** `UAHChapterSubsystem::TickCountdown` returns true on the tick it reaches zero; the director raises `SIGNAL TRANSMISSION COMPLETE`, fades out, and reloads the last checkpoint. Containment has failed and the outbound Veil carrier is away. Because expiry now costs the player a run, `UAHCheckpointSubsystem::CaptureCheckpoint` stores the *full* window rather than the live remainder - the deadline is per attempt, so a checkpoint taken at 00:05 is not an unwinnable loop.
- **Queued stage beats are bounded by their objective window.** `UAHDialogueSubsystem::DrainPendingStageEntries` drops a queued beat whose stage belongs to an earlier objective index than the chapter's current one, so an Escape beat can no longer arrive a stage late from behind the terminal sequence. The window is the objective index, not the raw stage, so beats that share one (`CathedralInterior`/`SaelTransmission`, `Escape`/`OtherLucian`) still play.

## Known gaps (decided, not defects)

- **The cast has faces.** `AHStoryPeople::Become` turns the mannequin bodies of Lucian, the Other Lucian and Maya into people with the armour on and the helmet off; Sael, Ivo and the civilians exist too. They are our own, made from rules in `Scripts/creatures/source/people` and brought in by `Scripts/AuthorPeople.py`, on the mannequin's skeleton, so every animation of the game fits them. Where a build has no people, the helmeted soldier stands in. The motion is the game's own; there is no motion capture.
- **No voice, music or production sound.** The audio layer is an authored integration palette, not a final mix.
- **The present-day epilogue has no authored zone.** It is retained for save compatibility and is not a Level One objective, so its section still renders from the runtime primitive fallback.

## Verification

`Scripts/Run-AutomationTests.sh` builds `AshesOfHeavenEditor` and runs the automation suite headless (`-nullrhi -nosound`), then fails the run if any test is not `Success` or if fewer than `AH_MIN_LEVEL_ONE_TESTS` `AshesOfHeaven.LevelOne.*` tests actually executed — a filter that matches nothing must not report green.

**Run it before every pull request and commit the evidence file it writes.** The suite needs an
Unreal editor or commandlet, which no GitHub-hosted runner has, and this repository is public,
so a self-hosted runner is not an option: it would execute fork-authored code on the machine it
is registered to. Instead, a passing run records `Docs/automation-evidence.json` against a
SHA-256 of `Source`, `Config`, `Content`, `Scripts` and the `.uproject`, and
`Scripts/Validate-CrossPlatform.sh` — which runs on a hosted runner on every pull request —
rejects the change if that hash no longer matches the tree. Editing gameplay code without
re-running the suite therefore fails CI, which is the failure this is built to catch.
`Docs/` is excluded from the hash, so documentation-only changes do not force a re-run.

This is an honesty ratchet, not a security boundary: anyone determined to commit a false result
can. It exists because the realistic failure is forgetting to re-run, not lying.

`AshesOfHeaven.LevelOne.CampaignE2E.*` is the campaign lifecycle suite. It boots a standalone
world named as a Chapter One map with the real director and a possessed player, then:

- plays all twelve objectives through `UAHObjectiveSubsystem`, boarding and firing the Manticore and inspecting and confirming the failsafe terminal on the way, and asserts completion reached the disk (`PlaythroughPersistsCompletion`);
- captures a mid-run checkpoint, spends the run's health/armour/ammo/grenades and objective cursor, restores, and asserts every one of them came back along with encounter and Manticore state — then finishes the chapter anyway (`DeathReloadRestoresRunState`);
- finishes a chapter, destroys the world and the game instance, boots a second session through `AAHChapterOneGameMode`'s real restore path, and asserts Level One is still complete (`RelaunchKeepsCompletion`);
- asserts the failsafe clock reports expiry exactly once and never in a completed chapter (`FailsafeExpiryFailsTheMission`), and that a checkpoint inside the timed section stores the full window (`FailsafeClockIsPerAttempt`);
- asserts a queued stage beat from a passed objective window is discarded (`StaleStageDialogueIsDropped`);
- asserts every authored presentation zone streamed in and that no visible `SM_AH_*` debug primitive remains in the Transit or Cathedral corridor (`AuthoredPresentationZones`).

`Scripts/Run-LevelOneE2E.sh` is the packaged half, and covers the one thing an in-editor test
cannot: a real process boundary. It packages a Development build, launches it with
`-freshchapter -LevelOneAutoplay`, waits for the chapter to complete and for
`[Campaign][Save] chapter_complete id=Ch01 result=success`, terminates the process, relaunches
with no arguments, and asserts the `[Phase4.4][Runtime]` line reports `ChapterComplete=true` and
`Stage=EAHChapterStage::ChapterComplete`. Synthetic keyboard and mouse input does not reach the
packaged game on macOS here, so `-LevelOneAutoplay` completes one objective per timer tick
through the ordinary objective path — it drives the real progression, it does not write
completion directly. **What this does not cover is a human playing it**: movement, aiming,
combat difficulty, whether an encounter is survivable, and whether the level is any good remain
unverified by any automated run.

`Scripts/AuthorErebusStormCloud.py` authors `MI_Erebus_StormCloud` from the engine cloud master; it fails loudly if the engine renames a parameter rather than writing nothing.

`AshesOfHeaven.Combat.CombatantIsShootable` and `AshesOfHeaven.Combat.CorpseIsLootable` were failing on `main` as well: both spawned a combatant into a bare `UWorld` with no game instance, so `AAHCombatantCharacter::BeginPlay` could not reach `UAHEnemyAssetSubsystem` and the body never received its mesh, physics asset or loadout. Both are now latent tests on a standalone game-instance world that wait for the streamed definition, so the whole suite passes with an empty `AH_KNOWN_FAILURES`. That escape hatch stays available for a future inherited failure, and the runner fails if a listed test starts passing, so the list cannot rot.

`.github/workflows/cross-platform.yml` runs `source-validation`, `automation-tests` and `macos-shipping` on every pull request; the Windows/Android/iOS packages stay `workflow_dispatch`. `automation-tests` and `macos-shipping` need the self-hosted UE5 macOS runner and the `UNREAL_ENGINE_MAC_ROOT` repository variable, so treat them as required status checks — a repository without that runner configured skips them, and a skipped job is not a passing gate.

The Level One contract tests are:

- `AshesOfHeaven.LevelOne.NarrativeContract` — canonical lines, the exact casualty count, the Nysa closer, and the destruction-hold-covers-the-finale invariant.
- `AshesOfHeaven.LevelOne.ProgressionContract` — 12 objectives, stage/objective mapping, epilogue migration at any save version, and objective-index clamping.
- `AshesOfHeaven.LevelOne.StageDialogueQueue` — canonical lines replace a director's inline copy; a stage change landing mid-sequence queues its beat; a preempted beat resumes where it was cut.
- `AshesOfHeaven.LevelOne.ObjectiveCompleters` — every objective has a completer, and the Cathedral doorway trigger belongs to `FailsafeOrder`.
- `AshesOfHeaven.LevelOne.DialogueDoesNotRewindStage` — a late `Ch01_Sael` does not drag the chapter backwards, and an on-time one still advances.
- `AshesOfHeaven.LevelOne.CompletionFlagFollowsStage` — `bChapterComplete` tracks the stage instead of latching, so a debug jump backwards cannot freeze the failsafe clock.
- `AshesOfHeaven.LevelOne.TerminalShowsCasualtyCount` — `CasualtyText` reaches the authored `TerminalIntel` block on the terminal screen, and the figure is `11,407,231`.
- `AshesOfHeaven.Assets.Enemies.BodyMaterialsAreProjectAssets` — no enemy body material on either tier comes from `/Engine/`.
- `AshesOfHeaven.Chapter.ObjectiveChain` — now names index 11 `Ch01_SurviveDestruction`, so it measures the epilogue truncation instead of dodging it with synthetic ids.
- `AshesOfHeaven.LevelOne.UnrealMaterialContract` — every material the runtime loads by path resolves, including `MI_Erebus_StormCloud` for the cloud deck. A by-path load that returns null does not crash; it leaves the engine default material on the surface, which is how the Erebus sky was rendering on the stock volumetric cloud shader. `Scripts/Validate-CrossPlatform.sh` also asserts the material-instance files exist, so a deletion is caught on any runner.
