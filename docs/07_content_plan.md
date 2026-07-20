# 07 — Vertical Slice Content Implementation Plan

## A. World

| Worldspace | Cells | Contents |
|---|---|---|
| `WsWasteland` (exterior) | 5×5 × 160 m | Scrub terrain mesh (heightfield-lite as static mesh), road from town → dungeon entrance, 3 landmark props (crashed truck, water tower, billboard), 2 ambush points with raider spawns |
| `WsTown` — part of Wasteland grid (town occupies 2 cells) | — | 5 fake building shells (2 if cut), 1 enterable: **Rust & Barter** (merchant), town gate, brazier lights, 3 NPCs |
| `WsShop01` (interior) | 1 | Merchant interior: counter, shelves w/ loot-lite, vendor chest (restock), 2 idle markers, door back to town |
| `WsDungeon01` (interior) | 1 (long) | Service-tunnel dungeon: entry hall → ambush room → nest room (boss + quest item on corpse/table) → shortcut door back |

## B. Actors / NPCs

| EditorId | Kind | Faction | Role |
|---|---|---|---|
| `Player` | Player | `FacPlayer` | — |
| `NpcMara` | NPC | `FacTown` | Quest giver, town gate; dialogue tree Q1/Q2 |
| `NpcVendorGus` | NPC | `FacTown` | Vendor in WsShop01, barter dialogue |
| `NpcGuardTown` ×2 | NPC | `FacTown` | Patrol town perimeter (waypoint loops) |
| `NpcRaider` (template) | NPC | `FacRaiders` | Hostile; placed ×3 wasteland, ×5 dungeon |
| `NpcRaiderBossKreg` | NPC | `FacRaiders` | Dungeon boss, carries `ItemWaterChip` |

Factions: `FacTown` ↔ `FacRaiders` disposition -100; `FacRaiders` → player -100; `FacTown` → player 0 (+15 after Q1).

## C. Items (base records)

Weapons: `WpnFists`(implicit), `WpnPipePistol` (kinetic 8), `WpnHuntingRifle` (kinetic 22), `WpnTireIron` (melee physical 12).
Armor: `ArmLeatherJacket` (DR 5), `ArmRaiderScrap` (DR 8), `ArmMetalChest` (DR 14, vendor-only, rep-gated tier).
Consumables: `ItmStimpack` (+35 hp), `ItmDirtyWater` (+8 hp).
Loot/junk: `ItmScrap`, `ItmCaps` (currency), `ItmAmmo9mm`, `ItmAmmo308`.
Quest: `ItemWaterChip` (bQuestItem), `ItmMaraLetter` (Q2).
Perks (pick 1/level, 3 offered): `PrkGunNut` (+15% gun dmg), `PrkBarterer` (+10 barter), `PrkToughness` (+15 hp), `PrkScrounger` (more loot rolls), `PrkIronFists` (+50% unarmed), `PrkSwiftness` (+10% move).

## D. Quest chain

**Q1 `QstWaterChip` — "Something in the Pipes"**
1. Stage 10: Talk to Mara at gate → objective goto dungeon (map marker).
2. Stage 20: Enter `WsDungeon01` → objective kill Kreg (or all raiders opt-count 5).
3. Stage 30: Loot `ItemWaterChip` from Kreg.
4. Stage 40: Return to Mara → hands over chip (removed via tombstoned dynamic ref), +200 XP, +100 caps, `FacTown` rep +15, unlocks Q2 + vendor discount tier.

**Q2 `QstClearNest` — "No Vacancy" (re-uses dungeon)**
1. Stage 10: Mara offers cleanup: kill respawned raider pack (5, respawn triggered by Q1 completion via quest world-state spawn records).
2. Stage 20: Return → +150 XP, +75 caps. Repeatable flag OFF (repeat loop demonstrated by design, not radiant).

Dialogue trees: Mara (greeting → quest branches w/ stage conditions, rumor line), Gus (greeting → barter action → rep-gated "back room stock" line), Guards (bark lines).

## E. Asset list (placeholder-grade)

- Kitbash sets: CC0 post-apoc/industrial modular walls, crates, barrels, shanty pieces (Kenney/Quaternius/polyhaven) — imported via Assimp.
- Characters: 1 humanoid rig (CC0) + Mixamo-style CC0 clips: idle, walk, run, aim, fire-add, hit, death, punch. Re-skinned tint variants for raider/townsfolk/vendor.
- Weapons: 3 meshes (pistol, rifle, tire iron) + first-person offset transforms (no FP arms — HL1-style weapon-only viewmodel).
- Audio: CC0 — 2 gunshots, hit, punch, footstep ×2 surfaces, door, UI click/confirm, ambient wind loop, interior hum loop, 1 music loop (menu).
- UI: stb-baked font (e.g., OFL mono/condensed), 9-slice panel png, crosshair, icon strip (weapon/armor/consumable/junk/quest).
- Shaders: `standard.slang` (lit), `unlit.slang`, `ui.slang`, `debug.slang`, `sky.slang`.

## F. Data file manifest (Data/Base/)

`items.json`, `weapons.json`, `armor.json`, `perks.json`, `actors.json`, `factions.json`, `dialogue_mara.json`, `dialogue_gus.json`, `quests.json`, `worldspaces.json`, `cells_wasteland.json` (refs per cell), `cells_interiors.json`, `vendors.json`, `loottables.json`, `gamesettings.json` (tunables: xp curve, barter curve, aggro thresholds).

`Data/Mods/DemoMod/demomod.json`: overrides `WpnPipePistol` (damage + name "Polished Pipe Pistol"), moves one town crate, adds `ItmLuckyCap` to Gus's stock, deletes one wasteland barrel (tombstone demo).
