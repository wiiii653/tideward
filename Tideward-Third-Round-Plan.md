# Tideward third-round improvement plan

The second round added limited-reaction replays, readable telegraphs, Reduce Flashes, regional rules, post-ending challenges, regional music, CI and visual regression checks. Since then, 1.18 and 1.19 added Pixel Art, combo finishers and hero executions. See [the second-round plan](Tideward-Second-Round-Plan.md).

## Findings from v1.19.1

- Difficulty changes only the parry window (0.27 s, default, 0.13 s), incoming damage (×0.75, ×1, ×1.2) and Medusa's gaze. Enemy health, wind-up length, attack cadence and the number of simultaneous attackers do not change. Every bot profile clears about 96% of sites on all three difficulties.
- Ordinary sites are trivial. Early sites end in about 2.5 seconds with no damage, and the regular bot takes damage in only 411 of 1,296 fights.
- Medusa is a wall. Every bot profile fails all 12 Medusa trials on every difficulty, including Story, and takes 100–125 damage. The sweep cannot tell whether the bot ignores the gaze or the fight is overtuned. Mirror Warden drops to 6/12 on Hard.
- A defeat returns the player to the chart without showing what killed them or offering a quick retry.
- Builds differ only by character, technique and three linear gear tracks. Nothing changes from one expedition to the next.
- Second-round items still open: human playtest, HUD text size, CRT filter, physical controller and Steam Deck.

## 1. Make difficulty meaningful (highest priority)

- [x] Teach the replay bot to read gaze, cinder, current and flood warnings after its reaction delay, the same way it reads melee telegraphs. Re-run the sweep before tuning to tell bot failures from design walls.
- [x] Add a `DifficultyProfile` in `game.hpp` that sets enemy health, wind-up length, attack cooldown, the number of simultaneous attackers, incoming damage and the parry window. Story uses longer wind-ups and one active attacker. Hard uses shorter wind-ups, two attackers and about 15% more enemy health. Keep the current damage and parry values as the baseline.
- [x] Ramp enemy tempo slightly with each region so the Ivory Expanse plays faster than the Drowned Coast.
- [x] Tune toward provisional bot targets: Medusa ≥ 90% for the novice bot on Story, 50–70% for the regular bot on Standard and 25–40% for the expert bot on Hard. In mid-campaign fights on Standard, the regular bot should take damage in at least 40% of fights.
- [x] Record the new sweep in `docs/third-round-verification.md` and refresh `docs/replay-by-site.tsv`.

## 2. Explain defeats and offer quick retries

- [x] Record the last damage source in `Battle`, as an enemy type plus attack or a terrain hazard. The Defeat screen shows "Felled by …" with one contextual tip, for example "Leave the marked lane before the beam fires."
- [x] Add **Retry Site** to the Defeat screen. It restarts the same site from the pre-battle state through `Game` and works with keyboard, controller and mouse, using hit areas from `view_layout.hpp`. A retry follows the existing defeat rules and cannot duplicate rewards or bypass the checkpoint.
- [x] Add golden frames for the Defeat screen with a melee cause and a hazard cause.

## 3. Tide Boons for build variety

- [x] After each regional boss, the player chooses one of three boons from a pool of about ten. Offers come from a deterministic seed per expedition. Example boons:
  - **Undertow**: parries push nearby enemies back.
  - **Second Wind**: the first lethal hit in each battle leaves 1 vitality.
  - **Bloodtide**: kills restore 3 vitality.
  - **Slipstream**: dodges cost 25% less stamina.
  - **Ember Edge**: finishers set enemies alight for a short burn.
  - **Tidecaller**: regain a flare every three victories.
  - **Bulwark Oath**: guarded hits drain less stamina.
  - **Riptide**: the riposte charge lasts longer and hits harder.
- [x] Keep boon effects in the simulation and independent of frame rate. Show owned boons on the chart and explain them in the pause move list.
- [x] Save boons in a new `TIDEWARD-9` checkpoint format. Versions 1 through 8 keep their current migrations and start with no boons. On the chart, offer earlier saves one pending pick for each regional boss already defeated, so they need no special case.
- [x] Cover the v9 round trip, the v8 to v9 migration and malformed boon masks in the expedition test.
- [x] Add sweep runs with random boons. No single boon should raise the clear rate by more than about 10 points.

## 4. Expedition stats and ending summary

- [x] Track defeats, parries, ripostes, executions, flares used and play time per expedition, and save them in `TIDEWARD-9`. Migrated saves start at zero.
- [x] Show the totals on the ending screen after the warpstone is delivered and in a compact panel on the chart's pause screen.

## 5. Readability and display options (open second-round items)

- [x] Add a **HUD Text Size** option (Normal or Large) for the HUD, pickup labels, hazard timers and boss bars. Store it in `TIDEWARD-OPTIONS-6`, with earlier option files defaulting to Normal. Verify there is no overlap at 960 × 540 and 1280 × 800.
- [x] Add an optional **CRT** display filter, off by default, that layers a vignette, stronger scanlines and slight color fringing over Pixel Art. Text stays legible. It also goes in `TIDEWARD-OPTIONS-6`.
- [x] Add golden frames for Large text in a crowded Medusa frame and for the CRT filter.

## 6. Engineering

- [x] If `smoke.cpp` keeps growing, split the balance sweep from the frame captures.
- [x] Regenerate only the golden frames that change on purpose. Explain any changed reference in the verification document.

## 7. Release

- [x] Bump the version to 1.20.0 in `CMakeLists.txt` and add changelog and README sections for difficulty, defeat recap, retry, boons, stats, HUD text size and CRT.
- [x] Leave tagging and publishing to the maintainer.
- [ ] Still outstanding: an uncoached 5–8 person playtest, a physical controller and Steam Deck.

Start with the bot fix and difficulty profiles, because later tuning depends on trustworthy measurements. Defeat feedback follows. Boons and stats share the v9 save format, so build them together. Finish with options and release notes.
