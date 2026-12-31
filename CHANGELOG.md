# Changelog

## Unreleased

- Hold a direction with light or heavy for a different strike: toward the enemy, up, down, or away from it. Every hero has ten, each with its own reach, damage, wind-up, recovery, and motion. It works with keys, mouse, stick, and D-pad, and a direction pressed a moment after the button still counts.
- Blows differ in what they do. A thrust snaps an enemy back, a rising strike throws small ones into the air, a low sweep goes under shells and trips them, and a blow from above floors them and breaks the ground. Thrusts, rising cuts, sweeps, and blows from above each have a sound of their own.
- Strikes that go up, down, or away can take the place of a link in a chain.
- The arena shows every strike during the first crossings, and after that what each button would do right now. The pause screen compares the strikes by power, reach, and speed, and Controls lists them.
- Training has a lesson on striking in every direction.
- Repainted every arena as layered pixel art, with its own sky, landmark, floor, light source, and foreground: a moonlit quay, a dead orchard, a drowned abbey, and the floodgate on the Coast, a kiln road and a forge hall in the Ashen Reach, sunken steps and a crystal court in the Deep, and a marble arcade and Medusa's temple in the Ivory Expanse. Layers drift apart as you move.
- Lamps, spells, fire, and warnings light the floor. Fighters throw shadows, catch the light of the scene on their edges, and have a pale rim that sets them apart from the ground.
- Attack arcs, landing rings, hazards, and beams are now solid zones with a bright edge. Arcs and rings fill outward, beams close in from both sides, and the blow lands when they are full.
- Attacks leave a colored sweep and a burst where they connect, and struck bodies are thrown back. Dodges tuck into a roll, falls have weight, and footsteps match the ground covered.
- When a hero falls, the blow follows through, hazards play out, and the weather keeps moving. The scene used to freeze until the defeat screen opened.
- Rebuilt fire, frost, and lightning, and redrew the Wizard, the Sorceress, and Medusa with readable faces, hair, and layered clothes.
- The arena fills the whole screen. A portrait, gauges, and boss bar sit on top of it, and a title card names each place on arrival.
- The chart is a painted map of each region with a landmark for every site, marks for relics, court keys, and guardians, and a view of the selected place.
- The title, character cards, chapters, results, options, and ending are set inside the world of the game. Each character card goes through that hero's strikes.
- Every Tide Boon has an icon, shown when you choose one, on the chart, and on the pause screen.
- Large HUD text also enlarges the strike prompts.
- Fixed diagonal lines and rings that were missing from most of the screen while Pixel Art was on, including the edges of hazards and the Drake's landing ring.
- Art pixels keep one size at any window size. The default window used to mix 2 and 3 pixel steps and lose strokes of small text.
- Added Character Pixels to Options, which sets how finely heroes and enemies are drawn in battle: Match Arena (the default), Off for full detail, 2 px, or 4 px. It works with Pixel Art on or off and never coarsens health bars, attack warnings, or text.
- Options now use the `TIDEWARD-OPTIONS-7` format. Earlier option files still load, with Character Pixels set to Match Arena.

## 1.20.0

- Story, Standard, and Hard now change enemy vitality, wind-up and recovery times, and how many enemies can attack at once. Enemy tempo increases across regions, and Medusa was retuned using replays that react to hazard warnings.
- The Defeat screen names the finishing attack or hazard and gives a tip. **Retry Site** restarts with the site's original supplies and settings.
- Choose one of three seeded Tide Boons after each regional boss. The chart lists your boons and the battle pause screen explains their effects.
- Expedition totals include defeats, parries, ripostes, executions, flares used, and play time. They appear in the chart pause menu and after delivering the warpstone.
- Added **HUD Text Size** and an optional **CRT Filter** for Pixel Art. Large text enlarges combat labels and timers. CRT adds stronger scanlines, a vignette, and subtle color fringing while keeping text sharp.
- Checkpoints now use `TIDEWARD-9` and options use `TIDEWARD-OPTIONS-6`. Earlier files load with default stats and display settings. Each regional boss already defeated grants a pending boon choice.
- On Linux, the game prefers EGL so a failed GLX context no longer closes it before SDL can fall back.

## 1.19.1

- Fixed backward-looking walk cycles. Feet lift in the direction of travel, and fighters backpedal when retreating with their guard raised.

## 1.19.0

- Each hero has two gory executions for finisher kills, and consecutive kills alternate between them. Knight: Headsman and Waist Cleave. War Princess: Royal Verdict and Crowned Severance. Wizard: Arc Rend and Frost Shatter. Sorceress: Ash Pillar and Pyre Burst. Executions cut the real figure into pieces and add blood fountains, splatter, pools, and tumbling gore.
- Bosses keep their death pose. The hero's element strikes them, the Regent and Warden lose their armor, Medusa's snakes burst, the Tideheart erupts in brine, and the Drake loses a wing.
- With gore off, executed bodies stay whole and blood becomes sparks or brine. Reduce Flashes softens the lightning, ice, and fire flashes.

## 1.18.0

- Added Pixel Art, on by default: arenas, the title scene, and character select are drawn on a 480 × 270 pixel grid and scaled up with faint scanlines, while text stays sharp.
- Combo finishers now show a blade glint during the wind-up, trailing afterimages, an impact frame with bright silhouettes against a darkened arena, speed lines, a shock ring, and a camera punch-in. Reduce Flashes replaces the impact frame with a softer tint, and turning off Camera Shake removes the punch-in.
- The last enemy of a battle falls in slow motion under a FINAL BLOW banner.
- Options now use the `TIDEWARD-OPTIONS-5` format. Earlier option files still load, with Pixel Art turned on.

## 1.17.1

- Fixed an MSVC build error in the checkpoint tests so Windows packages can be built.

## 1.17.0

- Added Reduce Flashes, clearer boss warnings and pickup labels, and shorter, contextual chart hints.
- Added regional combat rules, a Mirror Warden follow-up attack, and post-ending One Hit, No Flares, and timed replay challenges.
- Added regional chart themes, escalating combat music, and a dedicated Warning Volume setting.
- Added Linux CI, visual regression checks, limited-reaction balance replays, and corrupt checkpoint tests.

## 1.16.0

- The Wizard wears a star-chart stole and carries a glowing crystal staff. The Sorceress wears layered copper robes and conjures a flame in her hand.
- Colored light and sparks mark collectibles, spell boundaries, melee strikes, and enemy attack warnings.
- Coastal storms bring rain and forked lightning that lights the arena. Ash drifts through the forge, currents sweep through the Deep, and flurries fall in the Ivory Court.

## 1.15.0

- Added the Wizard and Sorceress, with ranged frost and lightning spells and close-range flame attacks.
- Added shell chargers, reef stalkers, brine callers, and crossings with mist, swift patrols, or drifting currents.
- Added Flow and Breaker combat styles, Story and Hard difficulty, remappable combat controls, and remappable keyboard movement.
- Added high-contrast hazard colors, integer scaling, VSync controls, and a move list on the pause screen.
- Improved boss health and phase displays, hazard timing, hit feedback, chart animations, and arena lighting. The Tideheart now gives players more time to read its enraged swings and deals slightly less melee damage.
- Added layered combat sounds, boss hazard cues, parry and victory stingers, and percussion for Medusa’s final phase.
- Checkpoints from earlier releases still load. Characters and combat styles are stored in the expedition, with controls and display preferences saved separately.
