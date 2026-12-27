# Flycast Vita GXM · TA-OPT01

[Lire en français](README.fr.md) · [Credits](CREDITS.md)

**Experimental source snapshot for PlayStation Vita.** This port uses the native GXM graphics API to render Dreamcast games. No prebuilt VPK, BIOS or game is distributed here.

TA-OPT01 builds on AICA-OPT02. It changes how the Dreamcast Tile Accelerator (TA) parser decodes vertices and builds triangle strips in `core/hw/pvr/ta_vtx.cpp`. The later ARCH-OPT03 audio worker is outside this snapshot.

## Building locally

Use Linux with Python 3, Git, CMake, Ninja and [VitaSDK](https://vitasdk.org/). Install the port's Vita dependencies and set VITASDK to your SDK directory. From the repository root, run

```bash
export VITASDK="${VITASDK:-$HOME/vitasdk}"
export PATH="$VITASDK/bin:$PATH"
bash build-ta-opt01.sh
```

The script reuses the ON/OFF options recorded for TA-OPT01. External libraries and machine-specific paths may require local configuration. A clean build from this snapshot has not been independently verified. The local target is `build-vita-ta-opt01/GXM41TAOPT01.vpk`.

## Graphics testing

Check lighting, transparency and missing geometry. To isolate a regression, change one option at a time, for example `bash build-ta-opt01.sh -DGXM_TA_OPT01_NEON=OFF`. The other TA switches end in `DECODE`, `MEMORY` and `INDEX`.

Report the game region, exact scene, commit, build flags and whether the problem repeats. A known area to investigate is lighting in Resident Evil 3. Please do not attach game images, BIOS files or personal data.
