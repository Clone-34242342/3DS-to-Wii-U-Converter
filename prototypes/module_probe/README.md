# Native module loading probe

Run `make` here with `DEVKITPRO` pointing to a Wii U SDK with WUT and devkitPPC. It builds a launcher RPX and two synthetic game RPLs. The modules have a direct `rpl_entry` and no C runtime dependencies.

For the installed-title experiment, place all three outputs in the test title's `code` directory and set its launch argument to `converter_probe.rpx`. Use a distinct test title ID. Run `make stage-sd STAGING_ROOT=/path/to/sd` to place differently named copies of the modules in the SD library. Launch the title under Aroma with console logging enabled. The process stays open until you close it via HOME.

Look for `[converter-probe] title code A/B/A: PASS` and `[converter-probe] SD library A/B/A: PASS`. The probe acquires and releases each module, checks the exported structure size, ABI version, and game ID, then calls into module-owned state twice. Reloading the first module must start its counter over. The SD case uses Aroma-style `~/` paths and unique module names so the title-code modules cannot satisfy the SD loads.

On December 1, 2026, both cases passed in the local Aroma-enabled Cemu fork, using a synthetic title folder and an isolated emulated SD card. Confirm both cases on real hardware before relying on SD RPL loading. This probe does not exercise game-sized modules, save isolation, or launcher updates.
