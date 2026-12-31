# Second-round verification

## Scripted difficulty sweep

Run the software renderer and replay sweep with the dummy SDL drivers.

```sh
mkdir -p build/frames
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/Tideward --smoke build/frames
python3 tools/compare_frames.py tests/golden build/frames
```

The sweep pairs three deterministic seeds across four characters, 36 sites, three difficulties and three skill profiles. Each profile reacts 18, 24 or 30 ticks late at 120 Hz, commits to a response for several ticks, sometimes attacks through a warning and sometimes dodges in the wrong direction. Each site starts with full vitality, two flares, and one blade and coat upgrade. This controls for equipment when comparing sites. The sweep writes individual outcomes to `replay-results.tsv` and per-site clears, mean duration and mean damage to `replay-by-site.tsv`. The [current per-site results](replay-by-site.tsv) come from the [third round](third-round-verification.md). Duration includes hit stop and collection. Timeout is 90 seconds.

| Difficulty | Novice | Regular | Expert |
| --- | ---: | ---: | ---: |
| Story | 418/432 | 418/432 | 420/432 |
| Standard | 415/432 | 417/432 | 416/432 |
| Hard | 414/432 | 408/432 | 416/432 |

These figures include the directional strikes. The regular bot took damage in 489 of 1,296 fights, up from 411 before them. Its median fight lasted 5.12 seconds on Story and 5.17 on Standard and Hard. It cleared the Tideheart 12/12 on Story, 11/12 on Standard and 6/12 on Hard, down from 12/12 on Hard. There the bot presses heavy while it runs down out of a current. That is now the slowest strike of all, and it was hit during all eight of them. Mirror Warden clears fell from 11/12 on Story and 10/12 on Standard to 6/12 on Hard. All 12 regular-bot Medusa trials ended in defeat on each difficulty. Story gives players a shorter petrification, lighter gaze damage and a single gaze beam in the third phase. This still needs human verification.

The bots rarely press heavy with a push forward. Giving the casters a spell of their own there changed 53 of their 1,944 fights and no result, so Glacier and Wyrmfire have hardly been tested for balance.

The overall scripted clear rate stays at 96%. The provisional human targets are 95% for Story, 60–70% for Standard and 25–35% for Hard. Keep those targets provisional until the playtest provides a basis for tuning.

## Uncoached playtest

Recruit five to eight participants. Start each at a chart checkpoint with the Tideheart, Mirror Warden or Medusa available and rotate the starting site between participants. Use Standard for the first attempt, then let participants choose a difficulty. Give participants the same starting equipment and direct them to the in-game controls. Observe without coaching and allow them to stop at any point.

For each attempt record participant ID, input device, character, difficulty, site, elapsed time, deaths and outcome. Record the last site and reason if a participant stops. After each site ask what each warning meant, which input they tried, and what they would do on a retry. Keep observation and the participant’s explanation separate in the notes. Record first-attempt clears independently of clears after retries.

## Regression and hardware status

The Linux checks exercise the eight checkpoint formats, including truncations and malformed masks. The renderer smoke checks cover the campaign and controller input through an SDL virtual gamepad. They call for every strike with keys, mouse, stick and directional pad, and compare how the strikes look at 4 px. A second renderer run checks the layout at 1280 × 800. CI compares the smoke frames against references captured with SDL 2.32.10, including crowded pickup labels and the Fortify button. Text and effects are compared in 32-pixel tiles with a small RGB tolerance.

A physical controller and a Steam Deck still need hands-on testing. Keep macOS builds ad hoc signed for this round. Revisit paid notarization when wider macOS distribution is planned or Gatekeeper friction shows up in playtests.


## Trailer capture

```sh
mkdir -p build/promo
SDL_VIDEODRIVER=dummy ./build/Tideward --promo build/promo
ffmpeg -framerate 24 -i build/promo/%05d.bmp \
  -f f32le -ar 48000 -ac 2 -i build/promo/audio.f32 \
  -c:v libx264 -pix_fmt yuv420p -c:a aac -movflags +faststart -shortest build/promo/tideward.mp4
```

The trailer opens on the coast, then moves through character selection, caster combat, the Tideheart and Medusa. The Wizard clip begins at five seconds and the Sorceress clip at nine seconds. The audio comes from the game’s synthesizer and combat cues.
