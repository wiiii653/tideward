# Changelog

## Unreleased

- Added Character Pixels to Options, which sets how finely heroes and enemies are drawn in battle: Match Arena (the default), Off for full detail, 2 px, or 4 px. It works with Pixel Art on or off and never coarsens health bars, attack warnings, or text.
- Options now use the `TIDEWARD-OPTIONS-7` format. Earlier option files still load, with Character Pixels set to Match Arena.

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
