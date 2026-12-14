# Gladiatorial: design and roadmap

## 1. Pitch

Campania, AD 107. Trajan has promised Rome 123 days of games. You are a fifteen-year-old slave, Lucius or Livia, in the villa of Gaius Valerius Felix. You fetch water, walk the children to school and sweat in the fields. Beyond the farm, the Doctore trains fighters for the village games. Over weeks and months of play you grow up, grow strong, and fight your way from a wooden village arena to Capua, then to the Colosseum. There you face Tigris, Lion of the Empire, unbeaten in sixty-four fights.

Pillars:
1. **A life, not a level.** Days, sleep, ageing, chores, money, injuries. The arena means more because of the ordinary days in between.
2. **Readable, weighty combat.** Every attack has a wind-up you can read. Stamina governs both attack and defence. Skill beats button-mashing.
3. **Earned progression.** Stats come from what you actually do: carrying water builds Constitution, the palus builds Skill. There is nothing to grind except living.
4. **Roman texture.** Real places, terms and social order: dominus, lanista, doctore, missio, rudis, Fama.

## 2. Core loop

```
 dawn ──► chores (denarii, body stats) ──► training (skill) ──► arena (prize, Fama, injuries)
   ▲                                                                       │
   └──── sleep (heal, age, autosave) ◄── taberna / medicus / armourer ◄────┘
```

- Time: 30 real seconds per game hour, so the waking day (07:00–23:00) lasts about 8 minutes. Not reaching bed by midnight means collapsing, waking late with less energy.
- Energy is the daily budget, spent on chores, training and bouts. Food partly refills it; sleep refills it fully.
- Ageing: 1 year per 7 days. The arena age gates (16 / 18 / 20) set the pace of the campaign, so the early game is about growing up.

## 3. Stats (current balance)

| Stat | Effect | Raised by |
|---|---|---|
| Strength | damage × (1 + Str/40) | harvest, firewood, lifting stones, palus |
| Constitution | max health 80 + 2·Con, stamina, regeneration | water, errands, sparring |
| Agility | attack and roll speed, walk speed | errands, sparring, bouts |
| Weapon Skill | crit chance Skill/220, enemy reading | palus, sparring, bouts |
| Injury 0–100 | max health × (1 − Injury/150) | damage taken in bouts. Heals 8/night or by the medicus |
| Fama | chance of being spared on defeat | wins |

Gains are multiplied by `max(0.08, 1 − stat/70)`, so the first points come fast and mastery is slow.

## 4. Combat model

| Move | Stamina | Timing (before Agility) | Notes |
|---|---|---|---|
| Light cut | 12 | 0.62 s, impact at 45% | 45% chance to stagger an unarmoured target |
| Heavy blow | 26 | 1.15 s, impact at 55% | ×1.9 damage, always staggers, breaks guards. Has hyper-armour after 25% |
| Shield | drain per hit | hold | blocks 92% of a light and 70% of a heavy. The guard breaks at 0 stamina |
| Roll | 20 | 0.5 s, invulnerable for the first 0.38 s | can cancel attack recovery, not wind-up |
| **Parry** | none (refunds 10) | raise the shield within 0.16 s + Agility/600 before the blow lands | no damage. The attacker staggers for 1.05 s (1.3 s on a heavy) and is open to a **riposte** (×1.6 damage). Spamming the guard (two raises within 0.5 s) never parries. AI parries a fresh guard with chance Skill/160 |

**Feel (M1):** every blow has hit-stop (0.04–0.14 s of near-frozen time), trauma-based camera shake, synthesized sound, sparks on shields and moderate blood: droplets, sand stains, wounds on the body, and a pool under the fallen. A killing blow plays almost a second of slow motion. The crowd's volume follows the fight and roars on big moments. Blood, shake and hit-stop each have a switch in Settings.

AI chance to block a read wind-up is 0.15 + 0.65 × Skill/60. Chance to dodge is Agility/140. Aggression comes from Skill. Opponents punish staggers.

## 5. Content

**Village (Vicus Silvanus):** Brennus the Woodcutter, Marcus Pullus, then Gaius the Ox (Murmillo). Winning unlocks Capua.
**Capua:** Dacus (Thraex), Nereus of the Net (Retiarius), Sabinus the Butcher (Secutor), then Ursus of Capua. Winning unlocks Rome.
**Rome:** Draco the Thracian, Phoebus, Atrox (Hoplomachus), then **Tigris, Lion of the Empire**. Winning ends the story: the Emperor grants the rudis (freedom), and play can continue.

There are 18 chores across the three towns, 4 weapon tiers and 4 armour tiers, a taberna with dice, and the medicus.

## 6. From greybox to "top quality" (the art and animation pipeline)

The code was written so that real assets replace placeholders without changing gameplay:

| Placeholder now | Replace with | Where |
|---|---|---|
| Primitive bodies on pivots (`GladiatorCharacter::BuildLook`) | **MetaHuman** characters (built into UE 5.8) for the hero and main NPCs. Modular gladiator armour as skeletal-mesh parts (helmet, manica, greaves, shields per style) | `GladiatorCharacter` |
| Procedural limb animation (`UpdatePose`) | **Game Animation Sample / Motion Matching** locomotion, plus combat anim montages (light, heavy, block, hit, roll, death) from motion capture or a marketplace pack. The state timings in `UpdateCombat` become montage notify windows | `GladiatorCharacter` |
| Boxes and cylinders (`WorldBuilder`) | Modular Roman architecture kits from Fab (villa, insulae, temples, amphitheatre), Nanite meshes, landscape with PCG foliage. The builder's layout functions become a level-design guide, or drive PCG directly | `WorldBuilder`, new `.umap` per town |
| Tinted basic material | Material library (plaster, terracotta, travertine, marble, bronze, linen) | `GladAssets` |
| Canvas HUD | UMG/CommonUI widgets styled in Roman fashion | `GladiatorHUD` |
| Silence | Ambience (birds, market, crowd roar tied to hits), weapon foley, a score | new |
| Box crowd | Instanced animated crowd (vertex-animated) | `SetCrowdVisible` |

Recommended order: hero character and combat animations first (they decide how the game feels), then the arena, then the village, then the towns.

## 7. Platforms

| Target | Status | Notes |
|---|---|---|
| macOS | builds and runs | Metal SM5/SM6, Lumen + virtual shadow maps |
| Windows | config ready | must be packaged on a Windows PC (Unreal can't build Windows games from a Mac). DX12 |
| iOS / iPadOS | config ready (landscape, touch UI) | needs an Apple Developer account and signing; package from this Mac with Xcode |
| Android | config ready (arm64, Vulkan, landscape) | Android SDK/NDK is installed. Set the SDK paths in Project Settings → Android SDK |

Mobile plan: Unreal's mobile renderer turns off Lumen automatically. Keep the instanced-mesh batching (a whole town is a few dozen draw calls), add device profiles that cut shadow distance and crowd density, and use LODs for real art. "iOS" in the original brief is read as both Mac desktop and iPhone/iPad. Both are covered.

## 8. Roadmap

| Milestone | Content |
|---|---|
| **M0: vertical slice (done)** | Full loop: chores, stats, training, 11 bouts, 3 towns, saves, touch/gamepad/KBM |
| **M1: feel (code done; art pending)** | Done: hit-stop, camera shake, parry and riposte, synthesized sound and ambience, moderate blood with an off switch, settings menu, and the **Gladiatorial Art** slots for Fab meshes, anim blueprint, montages and sounds. To do: buy and slot in the Fab hero, animations and sounds (see `Docs/ArtPipeline.md`) |
| M2: depth | Fighting-style choice (Murmillo / Thraex / Retiarius move-sets), net and trident mechanics, stamina-based limb wounds, more chore variety (mini-games: harvest rhythm, carry-balance) |
| M3: world | Real Roman environments, day/night NPC schedules, characters with dialogue (the children, a rival slave, a lanista who buys your contract), side stories |
| M4: the long game | Seasons and festivals (Saturnalia, the Ludi Romani), multi-bout game days, animal hunts (venationes), a chariot sub-plot, the choice to buy freedom early or keep fighting |
| M5: ship | Platform packaging, performance passes per device, cloud saves, accessibility, localisation (EN/IT/DE/FR/ES) |

## 9. Decisions (settled 14 Dec 2026)

1. **Art:** Fab marketplace kits. See `Docs/ArtPipeline.md`.
2. **Death:** reload from the save made before the bout.
3. **Tone and rating:** moderate blood, rated 13+ or 18+, not aimed at children. Blood can be switched off in Settings.
4. **Monetisation:** a one-off premium price. The economy is tuned for fair progress, with no paid shortcuts or grind gates.
