# HANDOFF - GARGOYLE (plugin)

- `dsp/` the sound, new (nothing from the FM-1 mod): `Params.h` one table of all knobs, `Chips.h` sixteen chips as band-limited tables
  (8 places of RUNE x 5 depths of BITS), `Engine.h` voices, echo, hall (common/swtd_hall.h), GHOSTS, GROOVE, OMEN, limiter.
  Test and sounds: `g++ -O3 -ffast-math -fno-finite-math-only -std=c++17 -Idsp -Icommon tools/listen.cpp -o t && ./t folder` (`-v`: every chip).
- `src/Monsters.inc` the monsters as puppets of limbs, each with its own clock (`now`, `glance`); `src/Fire.h` the pixel fire of every torch.
  `gg_test film <dir> 60` writes a film strip to look at the movement.
- `src/Dungeon.h` draws everything into 1280 x 800 pixels, no JUCE. Rooms from `res/art` (made by `tools/make_art.py` out of `tools/art`).
- `src/PluginEditor.*` unseen hands over the picture. `tools/gg_test.cpp`: `standard` (all checks), `shots <dir>` (pictures).
  Build: `cmake -B build -G Ninja -DGG_TOOLS=ON && ninja -C build gg_test`.
- No section zoom (one picture of pixels), no MPE (the player's list).

## Open
- The knobs (`tools/knobs.py`): a stone ring with its marker, the room's figure upright in the middle.
- Independent check done, its findings fixed. Draft PR on hold: to be listened to (Windows test build). Then homepage card, manual, release.
