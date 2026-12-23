# GTA San Andreas PS2 Recompiled - PS3 Launcher

This repository is a GPL-3.0 PS3 launcher and build-tool scaffold for the
[GTA San Andreas PS2 Recompiled](https://github.com/batinium/gta-sa-ps2-recompiled)
project.

**It is not a game build.** It contains no disc image, PS2 executable,
recompiled game code, GTA assets, or generated `SLUS_209.46` output.
The user's own USA 1.03 disc image must be supplied locally.

The PS3 port is separated by milestone:

1. Audit and feasibility report
2. Tiny PS3 ELF with text output
3. CPU and memory benchmark
4. Basic RSX rendering
5. User-supplied disc image handoff

## Build

Use the GitHub Actions workflow in `.github/workflows/build.yml`. It installs
the PS3DEV/PSL1GHT toolchain and produces a `.self` plus a `.pkg` containing
only the bring-up launcher.

The workflow also prints the PPU and linker versions for the build record.

The bring-up screen exits with **Select+Start** or the **PS button**. The
PS-button route is serviced through `sysUtilCheckCallback()` in the main loop.

## License and credit

GPL-3.0. Credit: batinium and contributors to the upstream project. Grand
Theft Auto and San Andreas belong to their respective owners.
