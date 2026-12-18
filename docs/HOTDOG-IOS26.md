# iOS 26.5.2 on the OnePlus 7T Pro (hotdog, HD1913) - experimental

Based on the LG G8S port (`docs/G8S-IOS26.md`, branch `ci/g8s`): same SoC
(SM8150-AC, Adreno 640, UFS 3.0), so the hotdog changes are board-only.

## What is hotdog-specific

- `xnu/patches-26/0154-hotdog-oneplus-7t-pro-board.patch` (on top of 0151-0153):
  - `SWEET.h`: `SWEET_BOARD_HOTDOG` (keeps `SWEET_BOARD_BETALM` for the shared
    SM8150 code), panel 1440x3120 / 5760-byte rows, splash 0x9c000000,
    canvas 1125x2438 (19.5:9).
  - Framebuffer: the panel is larger than the iOS canvas, so the GPU scales
    up to fit (`sweetgpu=1`); the CPU fallback centres the canvas. GPU row
    pitch = panel pitch (5760, already a 64-byte multiple).
  - GPU: the panel buffer address is read at boot from the boot console (the
    shim takes it from the MDP); 20 MB GPU window, 32 MB pool (the corner
    staging image is 18 MB), zap region 0x99515000 (OnePlus
    `sm8150-oem.dtsi`; the QC default 0x98715000 is overridden).
    Panel stride is written to whichever pipes fetch the splash buffer
    (lm-split 720/720 = two pipes); normally nothing changes.
  - GPU memory pool: 0xc0000000+768 MB, 0x1c0000000+972 MB and
    0x200000000+1792 MB (8 GB phone). The G8S's 0xb0400000 range is not used.
  - Touch: Samsung S6SY761 at 0x48 on the same SE17 pins as the G8S
    (GPIO 55/56, reset 54, ATTN 122), bit-banged I2C; power = RPMh `ldoa17`
    3.008 V + gpio119 pull-up (1.8 V enable). Event protocol from OnePlus's
    `sec_drivers_s6sy761.c`. Boot-args: `sweettouchflip=1/2/3` (mirror x/y),
    `sweettouchfifo=1` (try the GENI FIFO), `sweettouchdelay=N`.
  - Keys: power = PON, volume up = PM8150 GPIO6, volume down = PM8150 GPIO7
    (OnePlus) or RESIN.
- `shim-hotdog/`: the G8S shim with the hotdog panel (two pipes: base = the
  lowest SRC0_ADDR, width = stride / bpp) and a RAM-range dump on the
  diagnostic screen. Same boot.img v2 layout as the stock OOS 11 boot.img.
  `dtb/hotdog/dtb` = the DTB section of the stock boot.img (not in git).
- `phone/wifi/wland.c`: `WLAND_MPSS_PA=8dc00000` for the OnePlus modem region.

## Not verified on a phone yet

- Where ABL puts the splash buffer (assumed 0x9c000000) and whether it uses
  one or two pipes: test 1 shows it.
- The low-bank end and RAM layout: test 1 shows ABL's `/memory`.
- Touch power (`ldoa17` through RPMh) and gpio119's TLMM tile (assumed SOUTH,
  like 54/55/56/122).
- GPIO7's PMIC config at boot (logged as `SWEET KEYS: gpio7-...`).

## Test 1: shim diagnostics (writes nothing)

```
fastboot boot shim-hotdog-diag-v0.img
```

Red screen: `FB base/w/h/stride`, `SDE cmd/pp/ctl/autoref/live`, `RAM at=/MB=`
lines (ABL's memory map), then a read-only UFS probe; it resets after ~3 min
(hold power + volume up to leave earlier). Photograph it.

## Test 2: XNU on the framebuffer (no root yet)

Kernel (`xnu` workflow artifact), GPU firmware from Android
(`/vendor/firmware/a640_sqe.fw a640_gmu.bin a640_zap.mdt a640_zap.b02`), then

```
tools/mkadt.py hotdog.adt --highmem --canvas-height 2438 --mem-size=0xc0000000
tools/mkpayload.py kernel.development.sweet hotdog.adt payload.bin --gpufw fw/ --cmdline "..."
DTB=dtb/hotdog/dtb shim-hotdog/build.sh payload.bin
fastboot boot shim-hotdog/out/shim-boot.img
```

## Root (after the user confirms partitioning)

iosroot partition carved from WINONEPLUS (shrink in Windows Disk Management,
then `sgdisk -n` + `-c iosroot` in TWRP), image built as in G8S-IOS26.md
(`tools/mkiosroot26-wsl.sh`, 20 GB), `dd` from TWRP, boot with `rd=ufsroot0`
(`ufsroot=iosroot`).
