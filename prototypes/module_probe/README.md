# Native module loading probe

Run `make` here with `DEVKITPRO` pointing to a Wii U SDK with WUT and devkitPPC. The output is one launcher RPX and two synthetic game RPLs.

For the installed-title experiment, place all three outputs in the test title's `code` directory and set its launch argument to `converter_probe.rpx`. Use a distinct test title ID. Run on Aroma with console logging enabled and look for `[converter-probe] A/B/A: PASS`. The process stays open for inspection until you close it via HOME.

The probe acquires and releases each module by name. It checks the exported structure size, ABI version, game ID, and two calls into module-owned state. Reloading the first module must start its counter over. A subsequent experiment should try the same modules from the intended shared storage location. Passing from the title's own code directory alone says nothing about loading from SD, nor about switching real game modules, memory limits, save isolation, or standalone WUP migration.
