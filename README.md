# retroarch-3dsx-forwarder

Nintendo 3DS HOME Menu CIA forwarder (`000400000BAC9900`) that launches RetroArch in `.3dsx` mode via Luma3DS `hb:ldr` + `aptSetChainloader`.

- Bypasses the 300-title HOME Menu limit without modifying `sdmc:/boot.3dsx`.
- Built-in Salamander resolution: reads `libretro_path` from `sdmc:/retroarch/retroarch-salamander.cfg` to launch the core in 1 step.
- Requires a working `000400000D921E00` host such as https://github.com/unfly93/3ds-modern-hbl-host.

## Build
Run `./build.sh` (requires `devkitARM`, `libctru`, `bannertool`, `makerom`).

## Credits & Assets
- `resources/template.rsf`: from libretro/RetroArch (`pkg/ctr/tools/template.rsf`)
- `resources/default.png`, `resources/libretro_banner.png`, `resources/silent.wav`: from libretro/RetroArch (`pkg/ctr/assets/`)
- Host dependency: https://github.com/unfly93/3ds-modern-hbl-host
