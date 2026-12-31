# Tideward

Tideward is a single-player action game for Linux, Windows, and macOS. Relight the coast's last beacon, cross the Ashen Reach, descend below the tide, and travel through the Ivory Expanse. Defeat all four region bosses and collect four keys to open Medusa's Court. The campaign has 36 battle sites, and the shortest route takes 28 crossings. Side routes remain available after the ending. Earlier saves that cleared the Tideheart continue in the Ivory Expanse.

Collect two of each region's three relics to open its main route. In the Ashen Reach, get out of the marked circles before falling embers land. Below the tide, move across the width of the marked lanes to escape currents. Between waves, you recover up to 10 vitality and 38 stamina. Each region boss grants full vitality and replenishes one flare on victory.

Walk over arena pickups to collect them. Vitality restores up to 28 health, Stamina restores up to 65 stamina, and Fury adds 10 damage per hit for seven seconds. Ward absorbs the next unblocked hit within 14 seconds. Watch for drops when the first enemy in a pair falls. Medusa starts with a Ward in her arena and exposes more pickups between phases. Her gaze petrifies on contact. Leave the marked beam before it fires and watch for a delayed second beam in the final phase on Standard and Hard.

After the final enemy falls, the arena stays open until you collect every remaining pickup and any court key. You can pick up Vitality and Stamina at full capacity once the area is clear.

Salvage buys field kits, damage upgrades through blade tempering or focus attunement, and coat reinforcement for reduced damage. Each gear upgrade costs five salvage for the first rank and eight for the second. The chart checkpoint preserves progress and gear. A save from an earlier version that cleared the Floodgate opens in the Ashen Reach when you select Continue.

Choose **Fortify Vitality** on the chart to raise your maximum and current vitality by 20. The first rank costs five salvage and raises the cap to 120. The second costs eight and raises it to 140. Each rank adds a two-opponent patrol (two extra enemies at 120 vitality, four at 140). These regional patrols fight in pairs before the site's regular defenders, including on boss crossings and replays. If the Storm Drake intercepts you, it attacks first. Your fortification rank is saved with the expedition.

## The four court keys

Look for key icons on the regional charts, beside the names of the caches. The Copper, Cinder, Pearl, and Ivory keys are guarded in caches, one per region. Clear a cache and walk over the revealed key to collect it and save the crossing. Select Medusa's Court on the chart to see which keys you still need. Caches cleared in older saves count toward the four keys, and completed campaigns stay accessible.

After defeating Medusa, collect the warpstone from her body. The chart returns to the Drowned Coast with **Lantern** selected. Choose **Deliver Stone** to light the beacon and finish the quest. If you quit while carrying the warpstone, **Continue** takes you back to Lantern. Expeditions completed in earlier versions keep their ending.

## Screenshots

[![Tideward title screen with a lighthouse under a full moon](docs/screenshots/title.png)](docs/screenshots/title.png)

| Drowned Coast chart | Storm Drake at Bell Reef |
| --- | --- |
| [![Regional chart marking a Storm Drake interception at Bell Reef](docs/screenshots/drowned-coast-chart.png)](docs/screenshots/drowned-coast-chart.png) | [![The Storm Drake breathes fire across Bell Reef as the knight sidesteps](docs/screenshots/storm-drake.png)](docs/screenshots/storm-drake.png) |
| **Iron Regent** | **Medusa's Court** |
| [![The Iron Regent confronts the War Princess in the forge](docs/screenshots/iron-regent.png)](docs/screenshots/iron-regent.png) | [![Overlapping gaze and cinder warnings in Medusa's Court](docs/screenshots/medusa.png)](docs/screenshots/medusa.png) |
| **Choose your character** | **Melee attack warning** |
| [![All four playable characters on the character selection screen](docs/screenshots/characters.png)](docs/screenshots/characters.png) | [![A raker's attack arc sweeps toward the War Princess at Orison Wreck](docs/screenshots/melee-warning.png)](docs/screenshots/melee-warning.png) |
| **The Knight's ten strikes** | **The strikes on the pause screen** |
| [![The Knight's five light and five heavy strikes as they land](docs/screenshots/strikes.png)](docs/screenshots/strikes.png) | [![The pause screen lists every strike with its effect, power, reach and speed](docs/screenshots/strike-list.png)](docs/screenshots/strike-list.png) |

## Run

- **Linux x86-64** — Extract the archive and run `./Tideward` from its extracted directory. The supplied binary uses the system SDL2 runtime (`libSDL2-2.0.so.0`), glibc 2.38 or newer, and libstdc++ with `GLIBCXX_3.4.26` or newer.
- **Windows x86-64** — Extract the ZIP and open `Tideward.exe`. Keep the included `SDL2.dll` next to the executable.
- **macOS 11 or later** — Extract the ZIP and open `Tideward.app`. The app supports Apple Silicon and Intel Macs and includes SDL2. GitHub builds use an ad hoc signature and have no Apple notarization. [Apple's guidance for opening downloaded apps](https://support.apple.com/en-us/102445)

The game generates its artwork and audio at startup. It runs offline.

### Choose your character

Select **New Expedition** to choose a character. All four use the same controls for attacking, guarding, and dodging.

- **Knight and War Princess** fight at sword's length, with slashes, heavy sweeps, and lunging thrusts.
- **Wizard** fires a quick Frost Bolt and a longer Lightning Lance. Both can hit multiple enemies lined up in front of him.
- **Sorceress** sweeps a Flame Fan in front of her and ignites a Fire Ring that hits enemies on all sides at close range.

Your checkpoint saves your character. Checkpoints created before character selection load as the Knight. If you already have a checkpoint, confirm again on the character screen to replace it. If the checkpoint cannot be loaded, the game copies it to `expedition.dat.bak` (or a numbered backup alongside it) before saving the new expedition.

If a checkpoint fails to save, the warning stays visible. Choose **Retry Save**, press F5, or click the left stick to save your current progress again. Quitting with unsaved progress requires a second quit action.

Select **Training** to try any character without affecting your expedition. Use the arrow keys or D-pad to move between characters and Enter or A to select, or click a character card.

### Strikes

Hold a direction as you press light or heavy to choose another strike. Toward and away are measured from the nearest enemy. Each cell names the sword strike, then the Wizard's spell and the Sorceress's.

| Direction | Light | Heavy |
| --- | --- | --- |
| None | Slash, Frost Bolt, Flame Fan. Quick, and opens a chain. | Cleave, Lightning Lance, Fire Ring. Breaks shells and staggers. |
| Toward | Thrust, Ice Needle, Ember Dart. Fast and far, but light. | Lunge, Glacier, Wyrmfire. A leap, a wall of ice, or a long jet of fire. |
| Up | Rising Cut, Ice Spire, Flame Spout. Lifts small enemies into the air. | Upheaval, Storm Pillar, Phoenix. Hurls enemies into the air. |
| Down | Low Sweep, Frost Nova, Scorch Wave. Goes under shells and trips small enemies. | Hammerfall, Icefall, Meteor. Slow, but floors what it hits. |
| Away | Parting Cut, Winter Step, Cinder Veil. Strikes and hops back. | Whirlwind, Thunder Ring, Backdraft. Hits on all sides and throws enemies back. |

The direction counts if you already hold it, press it together with the button, or find it a moment too late. Heavier strikes take longer to land and to recover from. The lower right corner of the arena shows what each button would do right now, and the pause screen compares the power, reach, and speed of every strike.

### Storm Drake

After three crossings, a winged marker appears over an open route on the regional chart. It moves after each victory. A red marker means the drake is hunting and will intercept that crossing. Beat the drake and the site's defenders to drive it off and earn three extra salvage. When the drake plants its feet and its jaws start to glow, sidestep the marked lane before it breathes fire. A flare can interrupt the wind-up if you're close enough.

Rakers sometimes commit to a long pounce, Bulwarks protect their front, and Wisps retreat after striking. Weapon trails and spell effects show where an attack lands. A warning on the ground fills up as the blow approaches, and the blow lands when it is full. Each attack damages an enemy at most once.

Shell chargers commit to longer rushes, reef stalkers circle and retreat, and brine callers summon flood rings. Check the chart for site conditions such as mist, swift patrols, and currents that drift during the warning before locking in place.

The Drake has 240 health on Standard. Its frontal scales absorb 55% of ordinary attack damage while it advances or attacks. Heavy blows alone cannot stagger it. Strike its flank, parry for a riposte, or punish its recovery for full damage. Blocking its claws drains stamina quickly. Below half health it moves faster and can follow a pounce with a wide swipe if you stay close.

The Drake can take flight at two-thirds and one-third health. Its shadow tracks you until the landing ring turns gold. Move outside the ring or dodge as the glow inside reaches its edge. Land a hit as its claws touch down, then watch for fire as it bounds away.

Boss vitality appears at the bottom of the arena, with phase thresholds marked during the Medusa fight. Hazard timers in the upper right count down to impact. If two hazards of the same kind overlap, the timer shows the next one to strike.

[![The Storm Drake locks its landing ring as the War Princess moves clear at Ash Jetty](docs/screenshots/drake-dive.png)](docs/screenshots/drake-dive.png)

### Training and rematches

Select **Training** from the title screen to practice movement, parries, ripostes, a three-hit chain, and a strike in each direction. Time a parry just before impact to charge your next strike. The charge lasts 2.5 seconds by default and adds damage on contact. Attacks, flares, and dodges entered just before recovery ends are queued briefly.

- **Three-hit chain** — Land `J`, then `J`, then `K` (`X`, `X`, `Y` on a controller). Queue each follow-up as the previous hit connects. The second light covers a wider area and can interrupt rakers and wisps. The heavy finisher hits harder and knocks enemies farther back.
- **Quick finisher** — Land a light hit, then press heavy to skip the second light. A miss or taking damage breaks the chain.
- **Executions** — A finisher that kills plays one of the hero's two executions, alternating between them. The Knight beheads (Headsman) or cuts enemies in half at the waist (Waist Cleave). The War Princess impales and flings foes (Royal Verdict) or takes their head under a golden cross (Crowned Severance). The Wizard splits a body with lightning (Arc Rend) or freezes and shatters it (Frost Shatter). The Sorceress burns enemies to ash in a pillar of flame (Ash Pillar) or makes them burst into burning pieces (Pyre Burst). Bosses keep their own death but are hit by the hero's element and burst apart in their own way. With gore off, bodies stay whole and blood turns to sparks or brine.
- **Directional links** — Hold up, down, or away for the next hit to put that strike into the chain. A heavy one ends it.
- **Dodge cancel** — Dodge during recovery after a confirmed hit to disengage early. The move still costs stamina.

Select a cleared battle site and choose **Replay** to fight again with full vitality and two flares. Replays use your equipped gear and Tide Boons. Replay results leave campaign rewards and stats intact. Results show the crossing time, parries, and damage taken.

On the chart, press T or the right trigger to cycle combat styles. Balanced uses the standard finisher. Flow trades damage and knockback for a cheaper finisher. Breaker spends extra stamina to push enemies farther and interrupt braced foes.

### Difficulty and retries

Choose **Difficulty** under Options. Story gives enemies less vitality, longer wind-ups and recovery, and a single attacker at a time. It also gives you a longer parry window, reduces incoming damage, and simplifies Medusa's final phase. Hard gives enemies 15% more vitality than Standard, faster attacks, and space for two enemies to attack at once. It shortens the parry window and increases incoming damage. Enemies also move and attack faster as you reach later regions. Difficulty changes apply when you enter a new battle.

The Defeat screen names the attack or hazard that felled you and gives one tip for avoiding it. Choose **Retry Site** with Enter, A, or the mouse to restart the same fight with its starting vitality, flares, and difficulty. You can also return to the chart to change your gear or approach.

### Tide Boons and expedition stats

Choose one of three Tide Boons after defeating each regional boss. Your expedition's seed determines the offers, and the chart lists the boons you own. The battle pause menu describes their effects. Slipstream reduces dodge stamina cost, Second Wind lets you survive one lethal hit per battle with 1 vitality, and Tidecaller restores a flare every three campaign wins. When you continue an earlier checkpoint, the game offers one pick for each regional boss you already defeated.

Open the chart pause menu with Esc or Start to see defeats, parries, ripostes, executions, flares used, and play time. The ending shows the same totals after you deliver the warpstone. Play time counts time on the chart and in campaign attempts. The expedition checkpoint saves both stats and boons.

### Display and audio options

Open **Options** from the title or pause menu to set audio, fullscreen, integer scaling, VSync, camera shake, gore, high-contrast hazard colors, Reduce Flashes, and Pixel Art. Pixel Art is on by default and draws the scene at half resolution with faint scanlines while keeping text sharp. **Character Pixels** sets the in-battle heroes and enemies to **Match Arena** (the default), **Off** for full detail, **2 px**, or **4 px**. **HUD Text Size** defaults to Normal. Set it to Large for bigger combat labels, strike prompts, pickup names, hazard timers, and boss information. **CRT Filter** adds stronger scanlines, a vignette, and subtle color fringing to Pixel Art. It starts off. Display and control preferences save separately from the expedition.

Warning Volume adjusts boss and attack cues separately from other effects. Medusa's final phase adds percussion to the battle music. Turning off Camera Shake also removes the finisher zoom. Heavy impacts retain their hit pause.

After relighting the beacon, select a cleared site on the chart and press **C** or click the **left stick** to cycle replay challenges. One Hit ends the attempt on the first damaging hit. No Flares removes flares, and 30 Seconds puts the crossing on a timer.

## Controls

These are the defaults. Open **Options → Remap Controls** to change keyboard movement or keyboard and controller combat actions. If the chosen key or button is already assigned, the two bindings swap. Arrow keys and the controller stick and D-pad always move.

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Move or select a chart location | WASD or arrows | Left stick in combat, D-pad in menus and combat |
| Select or cross | Enter | A |
| Light attack | J | X |
| Heavy attack | K | Y |
| Directional strike | Direction + J or K | Stick or D-pad + X or Y |
| Guard or parry | Hold L | Hold RB |
| Dodge | Space | A |
| Use a flare | F | B |
| Use a field kit from the chart | R | X |
| Switch region charts | Q / E | LB / RB |
| Temper blade or attune focus from the chart | U | Y |
| Reinforce coat from the chart | I | Right stick click |
| Fortify vitality from the chart | V | Back / View |
| Explore side routes from the ending | E | Y |
| Pause or go back | Esc | Start or B in menus |
| Toggle fullscreen | F11 or Alt+Enter | |

You can select chart locations and activate menu buttons with the mouse. In combat, left click attacks lightly, right click attacks heavily, and middle click uses a flare. Hold a movement key as you click for a directional strike. Heavy attacks deal full damage through shell armor and can interrupt many windups. Use a flare near enemies to stagger them. A field kit restores up to 38 vitality for two salvage. Winning a crossing restores up to 23 vitality, and attempts start with at least 40 vitality. Losing a fight opens the Defeat recap and **Retry Site**.

## Build from source

Use a C++17 compiler, CMake 3.20 or newer, and an SDL2 development package that exposes the `SDL2::SDL2` CMake target. The minimum SDL2 version is 2.0.18.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

On Windows, point `SDL2_DIR` at the matching SDL2 CMake package if CMake cannot locate it. Use the x64 SDL2 distribution and matching compiler. Alternatively set `CMAKE_TOOLCHAIN_FILE` for a vcpkg installation with SDL2. Run `cmake --install build --config Release --prefix ./package` to stage the executable and the SDL2 DLL on Windows.

On macOS, use Xcode's command-line tools and an SDL2 CMake package that provides `SDL2::SDL2-static`. For a universal build, build both SDL2 and Tideward with `-DCMAKE_OSX_ARCHITECTURES="x86_64;arm64"` and `-DCMAKE_OSX_DEPLOYMENT_TARGET=11.0`. Point `CMAKE_PREFIX_PATH` at the SDL2 installation and use the same install command to stage `Tideward.app`.

The tests cover buffered input, directional strikes on every input device, parries and ripostes, the Training Yard, persistent options, replays, earlier saves, pickups, the Storm Drake interception, active strike windows, the four court keys, and all 36 battle sites. Gamepads use SDL's game controller mappings.

On Linux, capture the same reference frames and run the balance sweep with the dummy SDL drivers.

```sh
mkdir -p /tmp/tideward-captures
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/Tideward --smoke /tmp/tideward-captures
```

The capture directory includes `replay-results.tsv` with 3,888 baseline trials across all sites, characters, difficulties, and bot profiles. `replay-by-site.tsv` summarizes the baseline, and `replay-boons.tsv` compares the solo and seeded boon loadouts. [Third-round verification](docs/third-round-verification.md)

See the [changelog](CHANGELOG.md) for release notes.
