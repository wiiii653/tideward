# Tideward second-round improvement plan

The first improvement round added the split renderer, impact feedback, regional weather and lighting, boss bars and hazard timers, and chart animation. It also added shell chargers, reef stalkers, brine callers, Story and Hard difficulty, Flow and Breaker styles, layered audio, reactive Medusa music, remapping, integer scaling, VSync and high-contrast hazards. See [the earlier plan](Tideward-Improvement-Plan.md).

## Findings from v1.16.0

- The scripted sweep cleared all 144 site and character combinations. 132 runs took zero damage, the median fight lasted 3.9 seconds, and the bot parried 17 times. Only 12 runs took damage. The Tideheart dealt the most at about 81.
- In the Medusa phase-three frame, gaze beams, cinder circles and particles obscure the Knight. Overlapping Stamina and Vitality labels are illegible.
- The Fortify Vitality detail overflows its button and the chart hint strip is crowded.
- Shake, gore and hazard colors can be adjusted. Hit white-outs and lightning need a separate flash setting.
- The release workflow checks pull requests and tags. Ordinary pushes have no CI. The two largest source files are main.cpp and game.cpp.

## 1. Measure difficulty first

- [x] Add 150–250 ms reaction delays, imperfect dodges and greedy attacks to the replay bot. Report clears, duration and damage by site at several skill levels.
- [ ] Evaluate Story around 95% clears, Standard around 60–70%, and Hard around 25–35% as provisional goals. Tune using actual player observations.
- [ ] Run an uncoached 5–8 person playtest. Record deaths, quit points and misunderstandings, prioritizing the Tideheart, Mirror Warden and Medusa’s Court.

## 2. Improve combat readability

- [x] Bound effects per frame, dim ambient particles during boss attacks and layer active telegraphs and the player above ambient effects.
- [x] Make overlapping warnings distinguishable by geometry or motion as well as color.
- [x] Fix pickup label collisions and Fortify text. Verify both with golden frames.
- [x] Add Reduce Flashes for hit white-outs, lightning and screen flicker.
- [ ] Optional. Consider adjustable HUD text size after playtest feedback.

## 3. Add content depth

- [x] Give each of the four regions a defining gameplay rule.
- [x] Add one or two mid-bosses or give existing boss phases distinct behaviors.
- [x] Unlock optional post-ending challenges using existing sites and enemies, including one hit, no flares and timed sites.
- [x] Add short in-world story beats at the region transitions and boss entrances to explain the rising waters.

## 4. Polish presentation

- [x] Add boss defeat sequences and a short beat for the first fight in each region.
- [x] Add character-specific idle and victory poses for the results screen.
- [x] Use larger contextual chart hints for the selected site.
- [ ] Optional. Consider a CRT or paper-grain display filter.

## 5. Improve audio

- [x] Add a calmer chart theme and an escalating combat theme per region.
- [x] Prioritize boss warnings in the mix. Add a dedicated volume control if feasible.

## 6. Strengthen engineering checks

- [x] Build and run CTest on Linux on pushes and pull requests.
- [x] Compare deterministic smoke frames against stored references with a small tolerance.
- [x] Split main.cpp into input, screens and loop modules, and game.cpp into routes, combat and persistence.
- [x] Exercise the checkpoint loader against corrupt files across its eight formats.

## 7. Prepare the release

- [x] Create a trailer and GIFs from captures and draft an itch.io page.
- [x] Exercise a virtual gamepad and the 1280 × 800 layout.
- [ ] Verify on a physical controller and Steam Deck.
- [x] Keep ad hoc macOS signing for this round. Revisit paid notarization after playtest feedback or wider macOS distribution.

Start with measurement and readability, then CI and visual regression checks. Follow with region rules and boss phases, then audio and release polish.

See [replay results and the playtest protocol](docs/second-round-verification.md), the [itch.io draft](docs/itch-page.md) and the [trailer](docs/media/tideward-trailer.mp4).
