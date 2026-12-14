# Gladiatorial

A 3D first/third-person game in Unreal Engine 5.8. You play a fifteen-year-old slave in a Roman villa in AD 107 and work your way from chores and the village arena to Capua, then to the Colosseum, to face Tigris, the best gladiator in the Empire.

This is the **first playable vertical slice**. The whole game loop works from start to finish. All art is placeholder geometry, generated in code (see "Why everything is code" below).

## Running it

Requirements: Unreal Engine 5.8 (installed at `/Users/Shared/Epic Games/UE_5.8`) and Xcode.

```bash
# Build (about 40 s from clean)
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" GladiatorialEditor Mac Development \
  -project="$PWD/Gladiatorial.uproject" -waitmutex

# Play in a window
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" \
  "$PWD/Gladiatorial.uproject" -game -windowed -ResX=1600 -ResY=900
```

You can also open `Gladiatorial.uproject` in the editor and press Play.

Useful flags (development builds only):

| Flag | Effect |
|---|---|
| `-touchui` | Shows the phone/tablet on-screen controls on desktop |
| `-phototour` | Plays through the game automatically, saves screenshots to `Saved/Tour/`, then quits. It never touches your save |
| `-dumpaudio` | Writes every synthesized sound effect and loop to `Saved/Audio/*.wav` |
| `F9` in game | Skips 7 days and adds 100 denarii, for testing the age gates |

## Controls

| Action | Keyboard / mouse | Gamepad | Touch |
|---|---|---|---|
| Move / look | WASD / mouse | sticks | left stick / drag right side |
| Run | Shift | L3 | Run |
| Use / talk | E | X / Square | USE |
| Light cut | Left click | RB | Cut |
| Heavy blow | F or middle click | RT | Heavy |
| Shield (hold) | Right click | LT | Shield. Raise it just as a blow lands to **parry** |
| Dodge roll | Space | B / Circle | Roll |
| Lock on | Q | R3 | Lock |
| 1st / 3rd person | V | D-pad up | View |
| Profile | Tab or C | Select | Self |
| Menu / save | Esc or P | Start | Menu |
| Menu choice | 1-5, arrows + Enter, or click | D-pad + A | tap |

## What's in the slice

- **Three locations** with their own layouts, built at load time. The village of Vicus Silvanus has a villa rustica, farm, ludus and a wooden arena. Capua has a domus, forum, baths and a stone amphitheatre. Rome has the Colosseum, forum, aqueduct and the Colossus.
- **Daily life.** A clock runs at about 8 real minutes per waking day, and each day the slave sleeps. A year passes every 7 in-game days, so the character grows from 15 to adulthood. The arenas will only take fighters of 16 (village), 18 (Capua) and 20 (Rome).
- **Chores** from the Dominus, 18 in all: shopping, the school run, harvest, water, firewood, horses, wine deliveries, the baths, letters to the forum, temple offerings. Each pays denarii and slowly builds Strength, Constitution or Agility.
- **Character profile.** Strength, Constitution, Agility and Weapon Skill. Health, stamina and energy. Injuries lower maximum health until treated by the medicus or healed by sleep. Also denarii, Fama (renown), arena record and gear.
- **Training.** Strike the palus to raise Skill, lift stones for Strength, and spar with the Doctore (nobody dies) for Skill and Agility. Gains shrink as a stat rises.
- **Combat.** Light cuts and heavy blows, each with a wind-up, an impact and a recovery. Holding the shield drains stamina, and the guard breaks when stamina runs out. Dodge rolls have invulnerability frames, and there are staggers, knockback, critical hits from Skill, and armour reduction. Opponent AI reads your wind-ups and blocks or dodges according to its Skill.
- **Career.** 11 named opponents across the three arenas, with fighting styles (Tiro, Murmillo, Thraex, Retiarius, Secutor, Hoplomachus) ending with Tigris, the champion. Winning gives prize money, Fama and injuries. Losing means the crowd decides: *missio* (spared, badly hurt) or death, which reloads the save made before the bout.
- **Feel.** Hit-stop, camera shake, sparks, moderate blood (spray, sand stains, wounds), slow motion on the killing blow, a crowd that reacts, and synthesized sound throughout: blades, shields, footsteps, birds, crickets and the arena crowd. Parry and riposte. Settings cover volume, blood on/off, shake and hit-stop.
- **Economy.** Taberna (meals, wine, dice), medicus, and an armourer with 4 weapon tiers and 4 armour tiers.
- **Saving.** Autosaves on sleep, before bouts and on travel. Manual save is in the menu.
- **Platforms.** Keyboard and mouse, gamepad, and touch (virtual stick plus buttons). Landscape iOS and Android settings are already in the config.

## Code layout (`Source/Gladiatorial`)

| File | Role |
|---|---|
| `GladiatorTypes.h`, `GladiatorData.cpp` | Profile struct, chores, opponent ladders, gear, balance numbers |
| `GladiatorGameMode` | Clock, chores, training, shops, bouts, travel, menus, photo tour |
| `GladiatorCharacter` | Primitive-built body, procedural animation, the whole combat model |
| `PlayerGladiator` | Camera (1st/3rd), Enhanced Input built in code, interaction, lock-on |
| `OpponentGladiator` | Arena AI |
| `Townsfolk` | Ambient people |
| `Interactable` | Beds, NPCs, chore points, palus, arena gate, travel cart |
| `WorldBuilder` | Procedural village / Capua / Rome, lighting, crowd |
| `GladiatorHUD` | All UI: bars, objective marker, menus, profile, touch controls, combat callouts |
| `GladFX`, `GladSynth` | Game feel: hit-stop, shake, particles, stains, sound playback; the sound synthesizer |
| `GladArtSettings` | Project Settings > Game > Gladiatorial Art: slots for Fab meshes, animations and sounds (see `Docs/ArtPipeline.md`) |
| `GladiatorGameInstance`, `GladiatorSaveGame` | Persistent profile and save slot |

## Why everything is code

This machine has the engine but none of Epic's template content (no Mannequin, no animations). So the slice has no binary assets at all: buildings, people, sky and UI are all generated at runtime. That keeps it buildable on any machine with UE 5.8 and easy to review in git. Real art plugs in at clear seams: see `Docs/ArtPipeline.md` for the Fab shopping list and where each asset goes.
