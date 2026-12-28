# Flycast Vita GXM — Dreamcast emulator for PS Vita

**English** · [Français — Émulateur Dreamcast pour PS Vita](README.fr.md) · [SH-4 recompiler](docs/SH4.md#english) · [Changelog](CHANGELOG.md) · [Roadmap](ROADMAP.md)

**Flycast Vita GXM** is an experimental PlayStation Vita port of [Flycast](https://github.com/flyinghead/flycast), a Sega Dreamcast emulator. It renders graphics through the PS Vita’s native **GXM** API. Its dynamic recompiler (dynarec) translates Dreamcast **SH-4** instructions into **ARMv7** code.

**Source code only.** This repository does not distribute prebuilt VPKs, BIOS files or games.

## Which branch should I use?

| Branch | Version | Use it for |
| --- | --- | --- |
| [main](https://github.com/fredredhat/flycast-vita-gxm/tree/main) | SH4-REG04 | Building the port and testing graphics on PS Vita |
| [experimental](https://github.com/fredredhat/flycast-vita-gxm/tree/experimental) | SH4-MEM01 | Testing memory access changes in the SH-4 recompiler |

Both branches support native GXM rendering, 4:3 output, stereo audio and an FPS counter. Both exclude DIAG04 probes. Vita performance for these snapshots remains to be measured.

Since TA-OPT01, REG04 has added arithmetic fixes and SSA optimizations. The ARM32 recompiler can reuse a floating-point register after its last read. The Vita title ID for REG04 is `FGXS00204`.

GXM port by **MR-XYZ** with assistance from OpenAI’s ChatGPT. See [credits](CREDITS.md) and [license](LICENSE).

## Building on Fedora or another Linux distribution

Use Linux with Python 3, Git, CMake, Ninja and [VitaSDK](https://vitasdk.org/). Install the port's Vita dependencies and set VITASDK to your SDK directory. From the repository root, run

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
bash build-vita.sh
```

The script reuses the ON/OFF options recorded for TA-OPT01. External libraries and machine-specific paths may require local configuration. A clean build from this snapshot has not been independently verified. The local target is `build-vita-sh4-reg04/GXM41SH4REG04.vpk`.

## Graphics testing

Check lighting, transparency and missing geometry. To isolate a regression, change one option at a time, for example `bash build-vita.sh -DGXM_TA_OPT01_NEON=OFF`. The other TA switches end in `DECODE`, `MEMORY` and `INDEX`.

Report the game region, exact scene, commit, build flags and whether the problem repeats. A known area to investigate is lighting in Resident Evil 3. Please do not attach game images, BIOS files or personal data.
