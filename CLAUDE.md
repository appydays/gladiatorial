# Gladiatorial: project status and working notes

**Status (14 Dec 2026): PARKED.** The owner paused the project to finish other work and to look into character models. Pick up from "Next steps" below.

A UE 5.8 C++ game. A 15-year-old slave in a Roman villa (AD 107) does chores, trains, and fights from the village arena to Capua to the Colosseum, to beat Tigris, the Empire's champion. Played over weeks or months. Targets: Mac and Windows desktop, iPad and Android tablets, iOS and Android phones.

Read first: `README.md` (run instructions, controls, features), `Docs/GameDesign.md` (design, balance, roadmap), `Docs/ArtPipeline.md` (Fab shopping list and where assets plug in).

## Where it stands

| Milestone | State |
|---|---|
| M0 vertical slice | **Done.** Full loop: 18 chores, stats, ageing, training, 11 bouts across 3 towns, shops, injuries and the medicus, saves, input for keyboard/mouse, gamepad and touch |
| M1 feel | **Code done, art pending.** Done: hit-stop, camera shake, parry and riposte, synthesized sound and ambience, moderate blood with an off switch, settings menu, and the Fab art slots (`UGladArtSettings`). Not started: real character meshes, animations and sounds, which need Fab assets the owner must add with their Epic account |
| M2–M5 | Not started (see the roadmap in `Docs/GameDesign.md`) |

All art is still code-generated greybox: engine basic shapes, tinted. No binary assets are in the repo.

## Decisions already made by the owner (don't re-ask)

- Art: **Fab marketplace kits** (not commissioned). The owner is currently investigating character models.
- Death: **reload** from the save made before the bout (no permadeath by default).
- Blood: **moderate**, rated 13+ or 18+, not for children. Keep the "Blood: Off" setting working.
- Pricing: **one-off premium**. No IAP, no grind gates.

## Next steps when resuming

1. Ask what character models and Fab assets the owner chose or added. Then fill the slots under Project Settings > Game > Gladiatorial Art (`Config/DefaultGame.ini`, `[/Script/Gladiatorial.GladArtSettings]`):
   - the hero meshes;
   - `AnimClass` (Epic's free Game Animation Sample is the recommendation);
   - the 7 combat montages;
   - the sound overrides.
   Then play-test and tune `MeshOffset`/`MeshRotation`, the sockets, and how montage timing feels.
2. Upgrade the blood placeholders to Niagara spray, decals and a skin-material mask (`Docs/ArtPipeline.md` §6).
3. M2 (depth): fighting-style move-sets (Murmillo, Thraex, Retiarius), net and trident, limb wounds, chore mini-games.
4. M3 (world): real `.umap` per town, with interactables placed in the maps and `ReloadLocation` pointed at them. A code change is required (see ArtPipeline §4).

## Git

- Remote: `https://github.com/appydays/gladiatorial.git`, branch `main`.
- `1e0f112` (M0) is pushed. Later commits (M1 and this file) are **local only unless pushed**. Run `git status` / `git log origin/main..` to check, and ask the owner before pushing.
- `Build/Mac/gladiatorial.PackageVersionCounter` changes on every package run; it's harmless.

## Build, run, test (macOS)

```bash
UE="/Users/Shared/Epic Games/UE_5.8/Engine"
# Editor target (needed for -game runs from the editor binary)
"$UE/Build/BatchFiles/Mac/Build.sh" GladiatorialEditor Mac Development -project="$PWD/Gladiatorial.uproject" -waitmutex
# Game target
"$UE/Build/BatchFiles/Mac/Build.sh" Gladiatorial Mac Development -project="$PWD/Gladiatorial.uproject" -waitmutex
# Play
"$UE/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$PWD/Gladiatorial.uproject" -game -windowed -ResX=1600 -ResY=900
```

- **Visual check:** add `-phototour`. It plays through all three towns, including a staged duel (heavy hit, parry, riposte), writes 23 PNGs to `Saved/Tour/`, then quits after about 3 minutes. It never writes saves (`bNoSave`). Read the PNGs to verify visuals: macOS `screencapture` has no permission here.
- **Audio:** `-dumpaudio` writes every synthesized sound to `Saved/Audio/*.wav`. Claude cannot listen, so check them numerically and ask the owner to listen.
- **Logs** go to `~/Library/Logs/Gladiatorial/<name>.log` (not `Saved/Logs`).
- **In game:** F9 skips 7 days and adds 100 denarii (tests the age gates). `-touchui` shows the mobile controls on desktop.
- **Packaging (Mac):** RunUAT BuildCookRun with `-pak`. `bUseZenStore=False` in `DefaultGame.ini` is required, otherwise the packaged app needs a Zen server and exits. Use the app from `Saved/StagedBuilds/Mac/` (the archive copy lacks `Contents/UE`). The last packaged M0 build is in `Packaged/Mac/` (git-ignored).
- **Platforms:** Windows can only be packaged on a Windows PC. iOS needs an Apple Developer account and signing. Android needs the SDK paths set in Project Settings.

## Architecture (`Source/Gladiatorial`)

- **Map:** there is no content map. The default map is `/Engine/Maps/Entry`, and `AWorldBuilder` builds the whole location at runtime from `Profile.Location`. Changing location reloads Entry (`ReloadLocation`).
- **`AGladiatorGameMode`** runs nearly everything: the clock, sleep, chores, shops, menus (`FMenu` with `TFunction` actions), bouts (`BeginBout`/`TickBout`/`EndBout`) and the photo tour (`TickPhotoTour`, with `TourTimers` for sub-beat steps).
- **`UGladiatorGameInstance`** holds the `FGladiatorProfile` (the story save, slot `Gladiatorial_Slot0`) and `FGladSettings` (device settings, slot `Gladiatorial_Settings`).
- **`AGladiatorCharacter`** is the base for everyone:
  - The body is primitives on pivots, posed procedurally in `UpdatePose`.
  - The combat state machine lives in `UpdateCombat`/`ReceiveHit`/`DoHitCheck`.
  - Parry needs a guard *press* within `ParryWindow()` of the impact. `BlockStartedAt` is set in `SetBlocking`, not on state entry, so holding the guard never counts.
  - `ApplyArt`/`PlayStateMontage` swap in a skeletal mesh and montages when the art settings name them.
- **`APlayerGladiator`:** camera (first and third person), Enhanced Input built in code (no input assets), lock-on, and trauma shake (`AddTrauma`, real-time).
- **`AOpponentGladiator`** is the arena AI. It idles whenever the game flow is not `Playing`.
- **`UGladFXSubsystem`** (a world subsystem) handles everything about feel:
  - hit-stop (global time dilation, counted in real time), shake, and instanced-mesh particles and stains;
  - floating callouts, which the HUD draws;
  - one-shot sounds as `USoundWaveProcedural` fed with PCM, stopped manually when done;
  - loops re-queued from the underflow delegate on the audio thread;
  - crowd and ambience levels from `UpdateAtmosphere`.
- **`GladSynth`** is DSP that builds all the sound effects and loops at startup.
- **`AGladiatorHUD`** is all canvas UI: menus, profile, touch buttons and pointer hit-testing.
- **Balance and content data:** `GladiatorTypes.h` and `GladiatorData.cpp`.

## Gotchas learned the hard way

- E and Space are both "use" and "confirm": `MenuChoose` ignores input for 0.2 s after a menu opens.
- Pawn capsules ignore `ECC_Camera`, or the third-person boom snaps in.
- The WorldBuilder root and its instanced meshes must be Static mobility.
- Motion blur is off (PPV and ini) so tour shots are crisp.
- Engine sources aren't installed (headers only). Check APIs in the `Classes`/`Public` headers under `/Users/Shared/Epic Games/UE_5.8/Engine/Source`.
- There is no Epic sample content (no Mannequin) on this Mac. Anything Fab must be added by the owner.
