# Shared runtime, system archives, and shaders

This fork starts from 3Dii U upstream commit `90ac09e`. Its existing WUP build links the Wii U runtime with generated game code into one RPX. The title packer also copies 3DS system archives, an extracted shared font, the game's shader index and shader programs, and its optimized fallback pack into each title. Runtime updates currently require new per-title executables.

## Runtime and launcher

Prototype one installed Wii U launcher with a GamePad library list. It owns the shared runtime, menus, settings UI, graphics, audio, and service implementations. The Builder emits a versioned game manifest, converted native code, and game-specific assets. The runtime opens the selected game in its own process. Retain per-game save and cache namespaces keyed by title and account.

The Converter library namespace is `edc83de4-6e36-4d27-961a-7a42dcaab123`, a UUID generated once for this fork and recorded in preserved-input manifests. The launcher and companion apps use it as a stable family identifier. Game saves are indexed by the original 3DS base program ID and the Wii U account within that namespace. Rebuilds and updates reuse those keys. The UUID does not replace the Wii U title ID, the console identity used for networking, or a per-game ID.

Installing a converted game publishes a durable library entry on its selected storage. That install remains usable after reboot and after any launcher update that supports its module ABI. Starting or closing a game does not remove its library entry. An incompatible runtime update must leave the installed game, its assets, and its saves intact, with a clear compatibility error and a path back to the previous runtime. The hardware acceptance test installs two entries, reboots, updates only the launcher, and launches both original entries again.

Use a small versioned C ABI between game modules and the runtime. Start with a minimal PowerPC RPL that exchanges callbacks and data with the launcher. Verify load, symbol resolution, memory requirements, exit, and switching between two payloads on Aroma hardware. A system RPL being loadable does not establish that a user RPL can load from the intended storage location. If teardown cannot safely reset all guest resources, relaunch the launcher process between games. Bump ABI versions only for incompatible changes. Fixes inside the ABI can ship as one runtime update. Changes to the recompiler's generated game code still require rebuilding modules.

A full WUP built with `--preserve-conversion-inputs` keeps the original base and update program inputs separately in `content/conversion-inputs`. This includes the raw ExeFS payloads and the decompressed ARM code. Its versioned manifest inventories retained and effective files by relative path, size, and SHA-256. Unmodified base and update RomFS images are already in title content. When a RomFS mod is applied, the Builder also retains the pre-mod images. This is the input format for future on-console conversion. Module generation, activation, and rollback are separate from this packaging step.

Keep standalone WUPs during migration. Explore optional thin Wii U Menu titles only after proving a supported way to pass a game ID to the launcher and verifying that existing saves can be imported safely.

## System archives

Provide an import action for the user's 3DS system files. Validate the archive IDs and format, then store one copy in runtime-managed storage for all games in the launcher. Start with a directory the launcher can access on SD. A single launcher-owned installed data area can be tested if users prefer USB or internal storage. A separate system-files app adds cross-title access and lifecycle requirements, so test that access on hardware before making it a required install. Individual games declare the archives they need. Keep user dumps and console keys outside the repository and releases.

To prepare an SD card for a shared-archive runtime test, run `python3 builder/shared_archives.py EXTRACTED_ROMFS_DIR SD_ROOT/3ds-converter/system-archives --activate`. The importer reuses matching archive blobs across immutable sets and verifies the selected blobs before publishing the index. The Wii U runtime checks for each bundled archive first, then resolves missing archive paths through the shared index. Existing standalone packages continue to bundle their archives. For an isolated hardware test, add `--shared-archive-probe` to a full Builder pipeline command targeting `--card`. It stages a separate Wii U Menu title and the shared SD data. The probe omits bundled archives and the unpacked shared font. The standalone title and its saves remain separate. Verify a title that requests the shared font, then check the same title with the shared index absent to confirm the dependency. Hardware results are pending.

## Shader storage and correctness

Give the launcher one shared shader library in its writable shared save storage, subject to hardware checks for capacity, access, and recovery. Keep the shader library in its own directory with a compact per-game index and separate it from each account's game saves. Every game requests shaders through the same launcher runtime interface. Share common built-ins and exact compiled blobs. Retain each game's vertex, geometry, material, and fallback selection keys. Keep generated cache entries versioned by shader semantics, stage, target, compiler, and binding layout. Reuse byte-identical programs safely and treat broader semantic deduplication as a separate correctness change. Stream the selected programs and keep a bounded resident cache. Install new indexes and library generations without discarding the previous generation before the new one is usable.

The eight Builder 2.0.2 packages built for the hardware test contained 134,182,344 bytes of fallback packs. Four were byte-identical, with five distinct whole-file hashes overall. Whole-pack deduplication alone would avoid 50,324,568 bytes for those inputs. Per-program deduplication may save more. This measurement covers the fallback packs only.

Start the renderer audit with identical captured draw inputs and a reference output. Record guest registers, vertex inputs and varyings, texture and sampler state, and render-target contents before and after the draw. Verify on GX2 hardware before promoting any correction. Prioritize attribute mapping and shader arithmetic, then clipping, depth/stencil, and blending. Keep an accurate fallback available while compiling specialized shaders. Match images and frame timings for the same scenes with warm and cold caches.

## Review standards

- Make build inputs traceable to a source revision, game dump and update identity, toolchain, ABI, and shader format. Record these in a build manifest.
- Keep runtime, content, and cache updates independently versioned. Validate dependencies before switching to a new generation. Exercise rollback and interrupted writes.
- Require a small regression fixture for a shared defect when existing tests cannot catch it. Record hardware scenes, what was measured, and where coverage remains incomplete.
- Treat visual correctness as the baseline. Measure frame-time percentiles and stalls alongside FPS, memory use, shader coverage, and file size before changing defaults.
- Make standalone WUP and shared-runtime changes reviewable independently. Keep legacy recovery and save migration paths through the transition.
