# Campaign drafts (shelved)

The Germany, Soviet and British campaigns (milestones 9.10–9.12, 75 missions
built by `tools/make_content.cpp` and `tools/campaign_*.cpp`) were shelved in
9.21: playtest round 1 found them too hard and some fords walled in by
cliffs, and the campaigns will now be made by hand with the Mission Maker.

Nothing was thrown away. This folder is laid out as a mod:

- **To play them:** copy `extras/campaign-drafts` into the game's `mods`
  folder and switch "Campaign drafts (shelved)" on under *Mods and creation
  tools*. They then appear on the Campaigns page as before.
- **To rebuild them:** `ninja make_content` in the build folder, then
  `./build/make_content content/ campaigns` (or `ger`, `rus3`...). The
  campaign maps are written here, not into `content/`.
- **Tests:** `tests/test_campaign_*.cpp` still load and play them from this
  folder, so engine changes can't silently break them.

Not shipped: the release build copies only `content/` and `mods/`.
