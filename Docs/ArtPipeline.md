# Bringing in Fab art

The game runs with code-built placeholders, and every placeholder has a slot that real art fills
without code changes: **Project Settings > Game > Gladiatorial Art** (saved to
`Config/DefaultGame.ini`, section `[/Script/Gladiatorial.GladArtSettings]`). Empty slots keep
the placeholder, so assets can come in one at a time.

Decision (Dec 2026): art comes from Fab marketplace kits. The rating target is 13+/18+, so
blood stays moderate and can be switched off.

## 1. What to get, in priority order

| Priority | What | Look for on Fab | Fills |
|---|---|---|---|
| 1 | **Locomotion** | Epic's free *Game Animation Sample* (motion-matching locomotion on the UE5 Mannequin) | `AnimClass` |
| 2 | **Hero bodies** | MetaHuman (built into UE 5.8) or a stylised humanoid kit on the UE5 Mannequin skeleton | `HeroMaleMesh`, `HeroFemaleMesh` |
| 3 | **Sword-and-shield combat animations** | "sword and shield", "one-handed melee", "combat animset". Must be retargetable to the UE5 Mannequin | the 7 montage slots |
| 4 | **Gladiator armour** | "gladiator", "Roman legionary", "Roman armour": helmets, manica, greaves, scutum, parma, gladius, trident | weapon and shield meshes, then armour variants per style |
| 5 | **Roman architecture** | "Roman", "ancient Rome", "Mediterranean village", "colosseum", "amphitheatre" | the WorldBuilder layouts (see §4) |
| 6 | **Sound** | "sword impact", "shield block", "crowd stadium", "medieval ambience", "footsteps sand" | `SoundOverrides`, `LoopOverrides` |
| 7 | **Townsfolk** | "medieval villagers", "ancient peasants", or MetaHumans in tunics | `TownsfolkMesh` |

Check each kit before buying:
- **Skeleton:** characters and animations should share (or retarget cleanly to) the UE5 Mannequin skeleton. Everything here assumes that.
- **Licence:** the standard Fab licence allows commercial games. Check anything marked "personal".
- **Platforms:** for phones, prefer kits that have LODs and modest texture sizes (2K). Nanite-only assets won't scale down to mobile.
- **One style:** mixing a photoreal kit with a stylised one looks worse than staying consistent with either.

## 2. Characters

1. Add the mesh to the project (Fab plugin in the editor, or the Epic launcher's "Add to project").
2. Open Project Settings > Game > Gladiatorial Art and set:
   - `HeroMaleMesh` / `HeroFemaleMesh`: the player.
   - `GladiatorMesh`: opponents and the doctore. If empty, they use the hero mesh.
   - `TownsfolkMesh`: villagers.
   - `AnimClass`: the locomotion anim blueprint. It must read speed and direction from the character, which the Game Animation Sample's blueprint does.
   - `MeshOffset` / `MeshRotation`: the defaults (0,0,-90) and yaw -90 suit the UE5 Mannequin.
   - `WeaponSocket` / `ShieldSocket`: `hand_r` and `hand_l` exist on the Mannequin. Add sockets in the Skeleton editor if a weapon sits wrongly.
3. For packaged builds, add the kit's content folders to *Project Settings > Packaging > Additional Asset Directories to Cook*. Assets referenced only from these settings are not found by the cooker on its own.
4. Press Play. The primitive body hides, while the placeholder sword and shield move to the sockets until real weapon meshes replace them.

## 3. Combat montages

Make an Anim Montage for each of: light attack, heavy attack, block (loop), dodge roll, hit react, death, and work (a lifting or digging motion for chores). Put each in its slot.

The game stretches each montage to its gameplay timing, so **balance never depends on the animation**:

| Montage | Plays over | Impact |
|---|---|---|
| Light attack | 0.62 s ÷ agility | at 45% |
| Heavy attack | 1.15 s ÷ agility | at 55% |
| Dodge | 0.5 s | invulnerable for the first 0.38 s |
| Hit react | 0.35 s (light), 0.65 s (heavy), 1.05–1.3 s after being parried | |

When choosing clips, pick attacks whose blade connects near those fractions of the clip. A heavy blow that lands at 90% of the clip will look late.

## 4. Environments

`WorldBuilder.cpp` lays out every town in code, and its functions double as a level-design brief: `BuildVillage` places the villa, square, ludus and arena; `BuildCity(bRome)` places Capua and Rome. The recommended route:

1. Make one `.umap` per location (Village, Capua, Rome) and dress it with kit pieces, using the code layout as a guide. Keep the gameplay positions: beds, NPCs, the arena centre and the gates.
2. Place the interactables (`AInteractable`) in the maps instead of spawning them.
3. Switch `ReloadLocation` from `/Engine/Maps/Entry` to the right map, and let `WorldBuilder` skip building when the map already has art.

This step is a planned code change (milestone M3). The character and sound slots above need no code.

## 5. Sound

Every effect has a key. Assign a Sound Cue or MetaSound (with random variations) under `SoundOverrides`:

`SwingLight, SwingHeavy, HitFlesh, HitHeavy, BlockWood, BlockMetal, Parry, Footstep, BodyFall, Roar, Coin, Click, PalusThock`

Ambience loops go under `LoopOverrides`: `Crowd, DayCountry, Night`. They must be set to loop.

To hear the current synthesized placeholders, run with `-dumpaudio`. Every sound is written to `Saved/Audio/*.wav`.

## 6. Blood (moderate, 13+/18+)

The current blood is code-drawn: droplets, sand stains, body marks and a pool under the fallen. With real art, the usual upgrade is:
- a Niagara blood-spray system in place of the droplet spheres, spawned from `UGladFXSubsystem::OnHit`;
- deferred decals for the sand stains;
- a "wetness/blood" mask parameter in the character skin material in place of the body marks.

Keep the **Blood: Off** setting working. It matters for store ratings and for players who prefer it.
