Tideward Improvement Plan
Based on a read of the wiiii653/tideward repository (README, code layout and screenshots). The game was not built or played, so gameplay points come from the docs and code structure, and graphics points from the screenshots.
What it is
Tideward is a C++17 and SDL2 action game on a 960×540 canvas with a fixed 120 Hz loop. It has four playable characters, 36 battle sites across four regions, and bosses. All art and music are generated in code, with no asset files. The code is about 6,000 lines: view.cpp is 2,600 and game.cpp is 1,600. The simulation is already separate from rendering, which makes everything below easier.
Phase 1: Foundations (do first)
• Visual capture pipeline. The --smoke mode already dumps frames. Extend it to capture a fixed set of frames (title, chart, each boss, hit moments) so you can compare before and after every graphics change.
• Split view.cpp into view_scenery.cpp, view_figures.cpp, view_ui.cpp and view_fx.cpp. The figure() function alone is about 550 lines. The layout constants in view.hpp (chart button positions and so on) should move into one layout table.
• One palette file. Colors are scattered through the drawing code, so define 12-16 named colors in one place. Changing the art direction later then means editing one file.
Phase 2: Graphics
1.  Unify the style. The backdrops are chunky pixel art, but the drake and the knight are smoother angular shapes with different edge treatment. Either render characters to a low-resolution target (about 480×270) and upscale it with the backdrop, or give everything the same outline and shading rules. This is the biggest visual win.
2.  Hit feedback. Add hit flashes (white-out of the target for 2-3 frames), directional impact sparks, dust on dodges and landings, and short motion trails on heavy attacks. Hit pause and shake exist already; the flash and particles are what's missing.
3.  Lighting and atmosphere.
    ◦ Add a soft vignette and gentle color grading per region.
    ◦ Add light from the beacon, the moon and the fire breath that tints the arena floor.
    ◦ Add region-specific ambience: drifting embers in the Ashen Reach, caustics and bubbles below the tide, snow-like ash in the Ivory Expanse.
4.  Character animation. Add idle breathing, anticipation frames before strikes, and follow-through after them. Telegraphing matters more here than in most games, because the combat relies on reading attack warnings.
5.  Readability.
    ◦ The bottom controls strip is permanent and small. Show it only in Training or for the first few fights, and add contextual prompts instead.
    ◦ Make the boss health bar wide and bottom-aligned, with a name and phase markers.
    ◦ Give hazard zones consistent shapes and colors by type (fire, current, gaze) so players learn the language.
6.  Chart screen polish. Animate the route lines, add a pulse on available nodes, show the drake marker moving, and add an obvious "cleared" visual.
7.  Transitions. Add fades or wipes between chart, battle and results, and a short entrance for bosses.
Phase 3: Gameplay and content
• Enemy variety. There are 8 enemy types for 36 sites, which will feel repetitive by mid-campaign. Add 3-4 new types, or variants with new behavior such as a summoner, a shielded charger, or an enemy that creates terrain hazards.
• Site modifiers. Reuse existing maps and enemies with a twist (low visibility, faster enemies, a hazard that moves) to stretch the content without new art.
• Difficulty options. Add a story/normal/hard setting or assist toggles such as longer parry windows. The tuned numbers (stamina, vitality, salvage costs) make an assist mode easy to build.
• Build depth. Upgrades stop at rank 2. Add a few sidegrades, for example blade upgrades that alter the combo rather than only raising damage.
• Balance pass. Use replay results (time, parries, damage taken) to find the sites where players are most likely to quit.
Phase 4: Audio
The effects are single sine sweeps with distortion, so this is the weakest part of the presentation.
• Layer a noise burst with the tonal sweep, add a short envelope, and add a little reverb, to give impacts weight.
• Give each character and boss its own sound set.
• Add stingers for parries, boss phase changes and victory.
• Make the music react to combat, for example by adding a percussion layer when a boss enters its final phase.
Phase 5: Release polish
• Add rebindable controls, and a colorblind-safe palette option that also helps with the red/orange hazard colors.
• Add a settings option for screen scale (integer scaling) and VSync.
• Add pause-menu info such as controls and a move list.
• Write a short changelog and release notes. The release workflow already builds Linux, Windows and macOS packages.
Suggested order
Phase 1, then graphics items 1-3 (style unification, hit feedback, lighting), then the audio weight pass, then enemy variety, then the rest. That gives the largest visible improvement for the least work.

## Implementation and verification

- **Foundations.** The renderer is split into scenery, figures, effects, and UI. Shared palettes and interactive layout live in their own headers. The split preserved 65 matching smoke frames.
- **Graphics.** The matched half-resolution trials lost weapon and armor detail, so characters retain native rendering with common outlines and hit lighting. Added hit flashes, sparks, dodge and landing dust, heavy trails, regional grading and atmosphere, and floor lighting. The chart animates open routes and the Drake marker and marks cleared sites. Combat has short fades and boss entrances, contextual controls, named hazard countdowns, and wide boss vitality bars with Medusa phase marks.
- **Gameplay.** Added shell chargers, reef stalkers, brine callers, and mist, swift patrols, and drifting-current conditions. Story, Standard, and Hard change timing and incoming damage. Flow and Breaker give finishers different stamina, damage, and stagger tradeoffs.
- **Balance.** The scripted sweep cleared all 144 combinations of site and character. Medusa’s Court lasted up to 15.60 seconds. The Tideheart dealt the most damage, so its enraged swings now take longer to wind up and its melee damage is slightly lower. The same Knight and War Princess replays took 80.91 damage after tuning, down from 86.13. Prioritize The Tideheart, Mirror Warden with casters, and Medusa’s Court in human playtests. Player quit rates still need observations from human players.
- **Audio.** Impacts use layered synthesis with short reflections. Added character-specific attacks, boss hazard cues, parry and victory stingers, and percussion during Medusa’s final phase.
- **Release polish.** Added keyboard and controller remapping, high-contrast hazard colors, integer scaling, VSync, and current bindings and moves in the pause menu. The changelog ships with the build. The release workflow checks that the Windows ZIP contains SDL2.dll alongside Tideward.exe.
