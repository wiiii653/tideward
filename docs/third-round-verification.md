# Third-round verification

## Difficulty sweep

Each sweep ran 3,888 battles at 120 Hz across 36 sites, four heroes, three paired seeds per hero, three difficulties and three reaction profiles. Every attempt starts with full vitality, two flares, and one blade and coat upgrade. This sweep equips no boons. The before-tuning run uses the repaired warning bot with the original v1.19.1 combat rules.

| Medusa trial | Before tuning | After tuning | Provisional target |
| --- | ---: | ---: | ---: |
| Story / Novice | 0/12 (0.0%) | 12/12 (100.0%) | At least 90% |
| Standard / Regular | 1/12 (8.3%) | 6/12 (50.0%) | 50–70% |
| Hard / Expert | 0/12 (0.0%) | 4/12 (33.3%) | 25–40% |

On Standard, the regular bot took damage in 115/216 fights (53.2%) in the Ashen Reach and Below the Tide, including their bosses. Before tuning it took damage in 77/216 (35.6%). The target was at least 40%.

### After-tuning clears across all sites

| Difficulty | Novice | Regular | Expert |
| --- | ---: | ---: | ---: |
| Story | 432/432 (100.0%) | 431/432 (99.8%) | 432/432 (100.0%) |
| Standard | 418/432 (96.8%) | 420/432 (97.2%) | 429/432 (99.3%) |
| Hard | 399/432 (92.4%) | 399/432 (92.4%) | 404/432 (93.5%) |

These are the 1.20.0 figures. The per-site results come from the later sweep [with directional strikes](#with-directional-strikes).

Run the sweep and capture the Linux software renderer frames with the dummy SDL drivers.

```sh
mkdir -p /tmp/tideward-captures
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/Tideward --smoke /tmp/tideward-captures
python3 tools/compare_frames.py tests/golden /tmp/tideward-captures
```

## Tide Boon sweep

The paired sweep ran 46,656 battles across 12 loadouts. In addition to the baseline, each boon ran alone at every site. The random loadout chose from actual seeded offers, equipping as many boons as the site allowed in normal progression, from zero on the coast to four at Medusa. Tidecaller adds a flare between victories, so the isolated battles start with the same two flares even when it is equipped. The expedition test verifies its three-win cadence.

| Loadout | Clears across all sites | Change | Medusa clears | Medusa change |
| --- | ---: | ---: | ---: | ---: |
| Undertow | 3765/3888 | +0.03 pp | 63/108 | +0.00 pp |
| Second Wind | 3802/3888 | +0.98 pp | 74/108 | +10.19 pp |
| Bloodtide | 3765/3888 | +0.03 pp | 63/108 | +0.00 pp |
| Slipstream | 3778/3888 | +0.36 pp | 66/108 | +2.78 pp |
| Ember Edge | 3764/3888 | +0.00 pp | 63/108 | +0.00 pp |
| Tidecaller | 3764/3888 | +0.00 pp | 63/108 | +0.00 pp |
| Bulwark Oath | 3764/3888 | +0.00 pp | 63/108 | +0.00 pp |
| Riptide | 3768/3888 | +0.10 pp | 63/108 | +0.00 pp |
| Surefoot | 3792/3888 | +0.72 pp | 74/108 | +10.19 pp |
| Deep Breath | 3765/3888 | +0.03 pp | 64/108 | +0.93 pp |
| Random Loadout | 3796/3888 | +0.82 pp | 70/108 | +6.48 pp |

The baseline cleared 3764/3888 battles overall and 63/108 Medusa battles. The largest single-boon gain was 0.98 percentage points overall. Against Medusa alone, Second Wind and Surefoot each added 10.19 points. Individual difficulty and skill groups contain 12 attempts per site, so a change of two wins moves a group by 16.7 points. The full breakdown is in `replay-boons.tsv` from the smoke capture.

## With directional strikes

The pixel-art redraw and the ten strikes per hero were merged onto 1.20.0 without changing the rules of either. The same sweep then ran on the merged build.

| Medusa trial | 1.20.0 | With strikes | Provisional target |
| --- | ---: | ---: | ---: |
| Story / Novice | 12/12 (100.0%) | 12/12 (100.0%) | At least 90% |
| Standard / Regular | 6/12 (50.0%) | 7/12 (58.3%) | 50–70% |
| Hard / Expert | 4/12 (33.3%) | 6/12 (50.0%) | 25–40% |

| Difficulty | Novice | Regular | Expert |
| --- | ---: | ---: | ---: |
| Story | 432/432 (100.0%) | 431/432 (99.8%) | 432/432 (100.0%) |
| Standard | 419/432 (97.0%) | 421/432 (97.5%) | 429/432 (99.3%) |
| Hard | 397/432 (91.9%) | 399/432 (92.4%) | 407/432 (94.2%) |

[Per-site sweep results](replay-by-site.tsv)

The bots cleared 3767/3888 battles, up from 3764. On Standard, the regular bot took damage in 117/216 fights (54.2%) in the Ashen Reach and Below the Tide. Two more wins put Medusa on Hard above her target. Twelve attempts are too few to retune her on.

Medusa fell in 66/108 battles without boons. Second Wind raised that to 76, Surefoot to 74, Slipstream to 70, and the random loadout to 71. Across all sites, no single boon adds more than 0.98 percentage points.

The sweep says little about the balance of the new strikes. The bots only aim one by accident, and 4.6% of their 16,532 attacks were directional. The playtest has to cover them.

## Display and persistence checks

The crowded Medusa and CRT captures were inspected at 960 × 540 and at 1280 × 800. The two pickup labels, cinder and gaze timers, Medusa's phase and vitality bar, and the control prompts remained separate. Glyph edges snap to the physical pixel grid at fractional scales. The CRT effect applies to the Pixel Art scene before text is drawn.

The expedition test covers checkpoint migrations from v1 through v8, the v9 round trip and malformed v9 data. It also checks legacy options versions 1–5, a v6 round trip, and rejection of an invalid HUD setting. The renderer smoke checks use temporary checkpoints and exercise defeat retries and boon choices through keyboard, virtual controller and mouse.

## Golden reference changes

The old reference set matched 88/88 on the same renderer at v1.19.0 and 63/88 at clean v1.19.1. The walking-animation fix in v1.19.1 changed those poses without refreshing its references. The comparator settings stayed the same.

| References | Reason |
| --- | --- |
| `boss-8-opening`, `character-select`, `coastal-storm`, `dodge-dust`, `drake-fire`, `field`, `melee-warning`, `raised-shield`, `sorceress-flame`, `sorceress-ring`, `training`, `war-princess-shield`, `wizard-frost`, `wizard-lightning` | Each current capture is pixel-identical to clean v1.19.1. The references now include that release's walking poses. |
| `boss-17-opening`, `boss-26-opening`, `boss-35-opening`, `boss-36-opening`, `floodgate`, `regent`, `tideheart`, `warden`, `medusa` | Regional tempo changes approach and attack poses. Medusa has new vitality and a dedicated active phase-two capture. The other boss captures show the fixed capture tick or the first clear if it comes sooner. |
| `accessible-hazards`, `cinder-impact`, `cinder-warning`, `court-key`, `drake-dive`, `drake-landing-dust`, `drake-retreat`, `fire-warning`, `gaze-warning`, `medusa-overlap`, `medusa-phase-three`, `reef-stalker`, `replay`, `shell-charger`, `warpstone-pickup`, `warpstone-recovered` | Warning avoidance, combat tempo, and equipped boons change the scripted paths and battle states at these cues. |
| `brine-caller`, `current-warning` | The Caller now has a dedicated Root Cathedral cast capture. The new Tideheart frame shows a charging current lane. |
| `ashen-chart`, `chart`, `checkpoint-retry`, `deep-chart`, `drake-chart`, `fortify-chart`, `ivory-chart`, `lantern-lit`, `lantern-locked`, `lantern-open`, `medusa-locked` | The chart adds the pause control and displays acquired Tide Boons. Combat results also change some chart resources and the timing of the drake marker. |
| `boon-choice`, `boon-moves`, `defeat-melee`, `defeat-hazard` | New selection, move-list, and contextual defeat coverage. |
| `ending`, `chart-paused-stats`, `options`, `medusa-large-text`, `crt-filter` | The first two show expedition totals. Options adds both display settings and each new display mode has an arena reference. |

### After the merge with the redraw

The merged set has 107 references. The 56 that 1.20.0 does not affect are pixel-identical to the redraw before the merge. The eight screens new in 1.20.0 are drawn in its style. Another 43 changed with the fights, the chart footer, the options list, the ending, or the place of a notice. The scripted expedition uses boon seed 1715. With 1701 the scripted player narrowly lost to the Mirror Warden once the merge changed its timing. `flood-warning` is now staged, because the script usually wins a relay before the tide floods it.

## Release verification

The Release build passed all three CTest cases on Linux. The capture comparison matched 96/96 references, and the per-site TSV and boon sweep repeated the recorded results. The staged Linux executable passed its self-test. Windows and macOS package builds, including verification of the Windows SDL2 DLL, await the release workflow.

The uncoached 5–8 person playtest, a physical controller check, and hands-on Steam Deck testing remain open. The 1280 × 800 check used the Linux SDL software renderer.
