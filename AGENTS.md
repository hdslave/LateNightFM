# Late Night FM

Late Night FM is an eight-voice four-operator FM instrument. The primary target is DriftOS on SP-16, with MPC Sample and macOS and Windows CLAP and VST3 editions. All editions use CLAP ID `com.hdslave.latenightfm` and preset provider `com.hdslave.latenightfm.presets`.

## Workflow

Read the workspace AGENTS.md and DEVELOPMENT.md for SP-16 work. On the author's Mac, read the MPC CFW guide and Workflow/plugins.md, Workflow/host-facts.md and Workflow/screen-pages.md before changing the instrument. Work on a topic worktree. Use the integrated build scripts, the shared job runner for custom commands and the landing queue for authorized updates to remote main. Keep builds, recordings and worktrees on project drives. Staging, deployment, operating hardware and publishing each need the owner's authorization.

## This plug-in

- Preserve the id, state tag LNFM, parameter ids, ranges, preset keys and the factory order. The first supported saved sounds use LNFM version 2. Keep the version in src/params.h, CMakeLists.txt and README.md in sync.
- All editions use src/engine.h. Maintain the fixed synthesis clock, phase feedback, bounded voice count and lock-free audio path. Avoid allocation, I/O, waiting, locks and host-rate-dependent envelope changes in process.
- The screen drives the same parameters as automation. Every six-parameter page maps to two three-control banks on MPC. Keep touch, encoder, changed-state indicators and host preset names coherent.
- Run the targeted tests in README.md. Save the original renders and fingerprints before altering sound. A performance-only change must retain them. Update baselines explicitly after checking intentional audible changes. Measure full-polyphony, voice replacement and automation peaks as well as average cost.
- Hardware timing, host simulation and offline instruction counts are distinct. Register outstanding physical checks in the shared hardware queue. Never promise glitch-free playback from offline runs.
