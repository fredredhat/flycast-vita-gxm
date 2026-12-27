# Flycast Vita GXM · SH4-REG04

[Lire en français](README.fr.md) · [Credits](CREDITS.md) · [SH4](docs/SH4.md#english) · [Changelog](CHANGELOG.md) · [Roadmap](ROADMAP.md)

**Experimental source snapshot for PlayStation Vita.** This port uses the native GXM graphics API to render Dreamcast games. No prebuilt VPK, BIOS or game is distributed here.

**Branch `main` · SH4-REG04 · `FGXS00204`**

REG04 includes arithmetic fixes and SSA optimizations since TA-OPT01. The ARM32 recompiler can reuse a floating-point register at its last read before a new write.

[main](https://github.com/fredredhat/flycast-vita-gxm/tree/main) holds REG04. [experimental](https://github.com/fredredhat/flycast-vita-gxm/tree/experimental) holds MEM01. Both keep native GXM rendering, 4:3 output, stereo audio and the FPS counter. DIAG04 probes are excluded. Vita performance remains to be measured.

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
