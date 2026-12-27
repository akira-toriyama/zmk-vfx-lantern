# CLAUDE.md

Claude Code notes: what breaks, where the reasoning lives (the source header),
how to build. Usage: [README.md](README.md). English only.

## What this repository is

- A ZMK module for a keyboard's per-key LEDs: lit while USB powers the
  keyboard (a split: the half) and ZMK's activity state is active, dark on
  battery and while idle, a boot light at boot and when USB power arrives
  (`CONFIG_LANTERN_ON_USB_POWER`, `CONFIG_LANTERN_OFF_WHEN_IDLE`;
  [src/on_usb_power.c](src/on_usb_power.c)), a split peripheral half dark
  for idle lit again at a key press of the other half, which the central
  relays (the wake, `CONFIG_LANTERN_WAKE_ON_HIT`; the same file; canon
  t-6ttk, 2026-10-28), and where the consumer gives
  the LEDs' supply pin, a `lantern,rail` node, the supply switched with
  the LEDs, so that they draw nothing on battery (`CONFIG_LANTERN_RAIL`;
  the same file); their
  picture, painted by the module itself, each LED the
  palette slot the consumer's node assigns to the key under it, and the
  countdown to the idle dark: the pictures cycling every ten seconds, the
  bands and then each colour of the palette after the first
  (`CONFIG_LANTERN_KEYS`, `CONFIG_LANTERN_COLOUR_0` to `_5`, the colours
  until the host's palette,
  `CONFIG_LANTERN_BRIGHTNESS`, `CONFIG_LANTERN_PICTURE_BRIGHTNESS`,
  `CONFIG_LANTERN_COUNTDOWN`,
  `CONFIG_LANTERN_COUNTDOWN_STAGE_MS`; [src/keys.c](src/keys.c), the node's
  tables and the board's measure [src/board.c](src/board.c), binding
  `lantern,keys`: the strip and `positions` required, `slots` optional,
  every key slot 0 without, `coords` optional where the keyboard has a
  `zmk,physical-layout`, whose key centres place the keys then); the
  pictures in place of the bands, one Kconfig choice
  (`LANTERN_PICTURE`, the bands `CONFIG_LANTERN_BANDS` by default; canon
  t-skdt tried the others one image at a time and chose the no picture;
  src/keys.c): the solid,
  every key in slot 0 (`CONFIG_LANTERN_SOLID`), the gradient, the colours
  blended across the board by the keys' x in `coords`
  (`CONFIG_LANTERN_GRADIENT`, which selects `CONFIG_LANTERN_GEOMETRY`), the
  scatter, the slots thrown over the keys at random by the node's
  `scatter-weights` and thrown again every ten seconds
  (`CONFIG_LANTERN_SCATTER`, `CONFIG_LANTERN_SCATTER_MS`), and the no
  picture, every key black under the effects, the boot light still the
  intro (`CONFIG_LANTERN_NO_PICTURE`); the
  effects that move the picture after a key, the thin ring, the disc, the
  stain, the crossing ring, the beams, the water, the dart and the
  heatmap, and the one that follows the held layer, the layer keys
  (`CONFIG_LANTERN_THIN_RING`, `CONFIG_LANTERN_DISC`, `CONFIG_LANTERN_STAIN`,
  `CONFIG_LANTERN_CROSS_RING`, `CONFIG_LANTERN_BEAMS`, `CONFIG_LANTERN_WATER`,
  `CONFIG_LANTERN_DART`, `CONFIG_LANTERN_HEATMAP`,
  `CONFIG_LANTERN_LAYER_KEYS`, each built into the
  image by the consumer's conf, off by default;
  one file an effect under src/effects/ on the engine of src/keys.c, the
  presses they draw from [src/hits.c](src/hits.c), the table and the node's
  `coords` through src/frame.h and `CONFIG_LANTERN_GEOMETRY`), and the
  pick of which built effects draw and in which colour, the host's over the
  central's port or a key's (`&effect <mask> <colour>`), kept across boots,
  or the Kconfig choice `LANTERN_EFFECT_DEFAULT` and `CONFIG_LANTERN_EFFECT_COLOUR`
  (`CONFIG_LANTERN_EFFECT`; [src/effect.c](src/effect.c), the effects' table
  [src/effect.h](src/effect.h), binding `lantern,behavior-effect`), and the
  next effect from a key (`CONFIG_LANTERN_EFFECT_NEXT`;
  [src/effect_next.c](src/effect_next.c), binding
  `lantern,behavior-effect-next`, the central only); the
  hit, each half's key presses relayed to the other half by the split
  central for the effects that cross the split (`CONFIG_LANTERN_HIT`;
  [src/hit.c](src/hit.c), binding `lantern,behavior-hit`); the layer, which
  keys the keymap's held layer binds and in which palette slot's colour,
  sent by the split central to the halves for the layer keys
  (`CONFIG_LANTERN_LAYER`; [src/layer.c](src/layer.c), the wire format
  [src/layer.h](src/layer.h), binding `lantern,behavior-layer` with the
  consumer's `layers` pairs; canon t-6ttk); the relay, the split central's
  one work queue and lit-half rule for both (`CONFIG_LANTERN_RELAY`, on by
  itself; [src/relay.c](src/relay.c)); the
  intros, what the boot light plays, one file an intro under src/intros/ on
  the same engine and table shape as the effects (the table
  [src/intro.h](src/intro.h), `CONFIG_LANTERN_INTROS`): the bands, a second
  of the palette's bands (`CONFIG_LANTERN_INTRO_BANDS`, on by default), and
  the star waves, a ten-second show in red, blue and green from the outer
  keys to the thumbs and back (`CONFIG_LANTERN_INTRO_STAR_WAVES`, off by
  default; canon t-5v1f), and the pick of which plays, the host's over the
  central's port or a key's (`&intro <mask> 0`), kept across boots, or the
  Kconfig choice `LANTERN_INTRO_DEFAULT` (`CONFIG_LANTERN_INTRO`;
  [src/intro.c](src/intro.c), binding `lantern,behavior-intro`; canon
  t-qvgv); the tempo, the effects that grow with a press's age up to twice
  as fast at eight presses a second over the last two seconds, and the pick
  of whether it runs, the host's or a key's (`&tempo <mask> 0`)
  (`CONFIG_LANTERN_TEMPO`, `CONFIG_LANTERN_TEMPO_PICK`,
  `CONFIG_LANTERN_TEMPO_DEFAULT`; the counting in src/hits.c, the pick
  [src/tempo.c](src/tempo.c), binding `lantern,behavior-tempo`; canon
  t-6ttk); the three picks' one
  mechanism, the store, the save and the resend ([src/pick.c](src/pick.c),
  `CONFIG_LANTERN_PICK`; each pick's file is one `LANTERN_PICK_DEFINE()` of
  [src/pick.h](src/pick.h), which writes its registrations, and a fourth
  pick would be another); the split link's peripheral
  latency, 0 while USB powers a split peripheral and the central's on battery
  (`CONFIG_LANTERN_USB_LATENCY`; [src/latency.c](src/latency.c)); the palette: six
  colours the host hands the
  central, which the central and every half
  keep in their settings (`CONFIG_LANTERN_PALETTE`;
  [src/palette.c](src/palette.c), binding `lantern,behavior-palette`); and
  the host's port, the central's USB CDC ACM port reading the
  palette's and the picks' lines (`CONFIG_LANTERN_PORT`; [src/port.c](src/port.c);
  the central is the device that runs the keymap, a split's central or a
  keyboard that is not a split, canon t-5tyw),
  and the host's tool that writes them, [tools/lantern_port.py](tools/lantern_port.py)
  (canon t-t63a, 2026-11-08: the path from a sprite's colours to the
  palette for a keyboard that is not canon's; its header is the host's side
  of the port, README's The host the consumer's text; stdlib Python 3.9,
  the floor macOS's `/usr/bin/python3`; it finds the device by its USB
  product string through ioreg on macOS and sysfs on Linux, never by a
  `/dev` name or the USB IDs, keeps no table of the words' names, since the
  firmware refuses an unknown one with its reason, sets 115200 and no other
  rate, and sends more than LINE_LIMIT spaces and a newline before the line,
  so that a leftover in the central's buffer is dropped rather than completed
  and run; an Opus refutation of the first draft, 2026-11-08, found the bare
  newline running a leftover set and its reply passing for the host's; a
  second refutation of the fix, the same day, found the tests' device thread
  able to hang the suite and the prelude's boundary unpinned, both fixed, and
  left two windows the host cannot close, traced in the sources and not
  reproduced: a complete line that a USB reset leaves in the CDC ACM ring,
  `cdc_acm_reset_port` clearing `rx_ready` but not the ring, which the next
  host's first packet feeds before its prelude; and a reply a central slower
  than `--timeout` writes after the next run's drain. `--wait` tries again
  only what a device that is away causes, `Failure.retry`, never a port
  refused for permission or held by another program). Each
  source's header carries its design and every reason.
  Device names follow canon's
  [docs/glossary.md](https://github.com/akira-toriyama/canon/blob/main/docs/glossary.md):
  Cyboard Imprint (the halves), Imprint Dongle, Prospector Dongle.
- Two roles in one tree ([config/west.yml](config/west.yml)): a Zephyr module
  (`zephyr/module.yml` with `dts_root`, `dts/bindings/`, `src/`, `Kconfig`,
  `CMakeLists.txt`; no shield, no board) and the zmk-config (`config/`,
  `build.yaml`) that CI and [scripts/build.sh](scripts/build.sh) build:
  Cyboard's stock Imprint halves and its `imprint_dongle` shield plus the
  consumer-side lines each needs (`config/imprint.conf`, `config/imprint.overlay`,
  `config/imprint_left.conf`, `config/imprint_right.conf`,
  `config/imprint_dongle.{conf,overlay}`,
  `config/palette.dtsi`, `config/hit.dtsi`, `config/layer.dtsi`,
  `config/effect.dtsi`, `config/intro.dtsi`, `config/tempo.dtsi`,
  `config/effect_next.dtsi`, `config/pick_keys.dtsi`): the left half with
  the module's defaults (the bands, the countdown, the bands intro, no
  effect), the right half with canon's lines for a half (the no picture,
  the countdown off, both intros, every effect, the tempo and, with ZMK's
  sleep off, the wake; canon t-a0c6), so that a change which breaks canon's
  halves fails here first,
  and ZMK's own Corne shield on the nice!nano (`config/corne.dtsi`, what the
  halves share, which `config/corne_left.overlay` and
  `config/corne_right.overlay` include to add their half's `chain-length` and
  `positions`, since a key position counts across the whole split;
  `config/corne.conf`, `config/corne_left.conf`; canon t-41g7): a standard
  split with a `zmk,physical-layout` and the per-key strip ZMK's underglow
  would drive, built with the least a consumer writes, no `lantern,rail`
  node, no `slots`, no `coords`, every effect, both intros, the tempo and
  two of the conf's colours, so that the
  rail-less rule, the slot default and the layout's places compile for a
  keyboard that is not the Imprint; its left half, the central, with the
  host's port the nice!nano's devicetree lacks (`config/corne_left.overlay`
  adds the `zephyr,cdc-acm-uart` node, `corne_left.conf` the `SERIAL` that
  `USB_CDC_ACM` depends on; canon t-c95r, 2026-11-08), the consumer's shape
  without a dongle, so that `src/port.c` compiles on a half (the XIAO BLE's
  board carries the node and `SERIAL`, so the dongle's conf writes none of
  it); and ZMK's own Reviung41 shield on the nice!nano
  (`config/reviung41.overlay`, `config/reviung41.conf`; canon t-5tyw,
  2026-11-09): a keyboard that is not a split, with a
  `zmk,physical-layout` and ZMK's 11-LED underglow strip, the host's port
  on the keyboard itself (the overlay adds the node the nice!nano lacks),
  the palette's, the picks' and the effect-next key's nodes and no hit or
  layer node, every effect but the layer keys (a BLE split's, the Kconfig
  dependency) and both intros, so that the port, the sends and the
  crossing ring without the hit compile where no split is. The halves
  have an overlay each because ZMK reads one user overlay a
  build and tries the shield directory's name before the shield's
  (`corne.overlay` before `corne_left.overlay`, `imprint.overlay` before
  `imprint_left.overlay`, but `imprint_dongle.overlay` before
  `imprint.overlay`, since Cyboard's dongle shield has a directory of its
  own: zmk `app/boards/post_boards_shields.cmake`); a shared `corne.overlay`
  took the left half's build on 2026-11-08 and left the port out. With Cyboard's stock roles the Imprint's
  left half is a split central (canon's is a peripheral), as the Corne's:
  the check builds compile the palette's and the picks' central side on the
  left halves, the dongle and the Reviung41, their half side on every half. Every check
  build's `lantern,keys` node takes the chain in key order (`positions`), a
  placeholder a consumer replaces with its measurement. The Corne's halves
  each name their own keys; the Imprint's two halves share one list, which
  only a build check can.
- The one consumer, [canon](https://github.com/akira-toriyama/canon), pins
  this repository by commit SHA in its `config/west.yml` and carries the real
  overlays and confs; a merge here reaches the halves with canon's pin bump,
  which moves every canon image's firmware stamp (canon's CLAUDE.md).
- The sibling module [zmk-vfx-beacon](https://github.com/akira-toriyama/zmk-vfx-beacon)
  (the status advertisement) is the model for this repository's shape; the two
  stay separate on purpose (canon t-26y4, 2026-10-19).
- The name is ZMK's module rule `zmk-<type>-<description>` (ZMK docs, Module
  Creation) with type `vfx`, "RGB animations": `zephyr/module.yml`'s name,
  the repository and a consumer's west project and path are all
  `zmk-vfx-lantern`, never the old `zmk-lantern` (canon t-g1p7, 2026-11-09;
  a rename moves all four together, canon's `build-zmk.sh --module` matches
  the module.yml name against its west project).
- Tasks: the furrow board in
  [akira-toriyama/projects](https://github.com/akira-toriyama/projects). The
  `canon t-…` ids in this file are its tasks (`.furrow/bodies/<id>.md`).
- README is written for a consumer, in the order a consumer reads it: what has
  run on a keyboard (Status), the least, the options, what it does. No canon
  task ids, dates or history there (canon t-41g7); they live here. canon is
  named only in its section The one consumer, the one before License (the one
  keyboard, its host and its patch), and is "the one consumer" elsewhere.
  - The same rule holds for `docs/sprite-colours.md`, which README's The host
    points to, and for Kconfig help and the bindings' descriptions (canon
    t-e5pa, 2026-11-10). What those carried is in Invariants, the item What the
    consumer's text leaves here.
  - The comments of the `config/` files that README links name canon at most
    once in a file, with its address, and no task ids.
  - The hardware record, the last item of Invariants, is where a hardware fact
    and its date go. README's Status lists what has not run on a keyboard; the
    two change together.
- The comments of `src/` and `scripts/harness/` hold the reasons in force,
  without task ids or history (zmk-vfx-lantern#104). A reason has one place,
  the header of the file that acts on it.

## Build

- `./scripts/build.sh [shield | board:shield]... [--logging] [--kconfig CONFIG_X=V]...
  [--tag <name>] [--update]`, or `--clean` alone (its header has the flags, the
  workspace and the checks). Docker, workspace `$ZMK_WS`
  (default `~/.cache/zmk-vfx-lantern`), images `firmware/<shield>[-logging][-kconfig][-<tag>].uf2`,
  then a summary (sha256 prefix, FLASH, RAM, revisions).
  - One run at a time uses a workspace (`$ZMK_WS/.lock`): a second one, or
    `--clean`, stops at once with exit 1.
  - `--clean` deletes `ws/`, `module/`, `kconfig/` and `output/` alone: the
    harness's outputs, in the same default directory, stay. A run refuses, with
    exit 2, a directory that holds one of the four without both `ws/` and
    `module/`.
  - `--update` moves zmk@main and zmk-keyboards@zephyr-4.1. A run updates
    without it when `config/west.yml` is not the one of the last update that
    ended well (`ws/.west/lantern-updated`), or when that copy is missing.
  - One shield on two boards in a run is exit 2, since the shield alone names
    the image: run them one at a time with `--tag`.
  - `--logging` adds a USB port to log to, so a target that has the host's port
    then has two. It is ZMK's snippet `zmk-usb-logging`, because
    `CONFIG_ZMK_USB_LOGGING=y` alone builds only where the board chooses a CDC
    ACM node as its console, the Imprint Dongle's here (CI, 2026-12-23).
- The west topdir is never the module root: `$RUNNER_TEMP/ws` in CI, `$ZMK_WS/ws`
  locally, the repository passed as `-DZMK_EXTRA_MODULES` (as ZMK's
  `build-user-config.yml` does). Never `west init` inside the repository.
- [scripts/build-targets.sh](scripts/build-targets.sh) alone reads
  `build.yaml`, for `scripts/build.sh` and for CI's matrix.
- Per build directory (`$ZMK_WS/ws/build/<image name>/`): `build.log` (west's
  output, FLASH/RAM at its end), `zephyr/.config`, `zephyr/zephyr.dts`,
  `zephyr/zmk.map`, `zephyr/zmk.elf`.
- **Which Kconfig symbols and source files each target has, and has not, is
  `scripts/expect/<shield>.txt`.** [scripts/check-expect.sh](scripts/check-expect.sh)
  compares a build with it, in CI and in `scripts/build.sh`; an image with
  `--logging` or `--kconfig` is not compared. A pull request that changes
  `Kconfig` or `CMakeLists.txt` changes the six files too. What they do not say:
  - In `zephyr.dts` every target has a `palette` node (`compatible =
    "lantern,behavior-palette"`), and a half and the Reviung41 a `lantern_keys`
    node (`"lantern,keys"`). An Imprint half has a `lantern_rail` node
    (`"lantern,rail"`) and the strip's `chain-length = < 0x1d >` (29); a Corne
    half has no rail node and `< 0x15 >` (21). The Corne's left half and the
    Reviung41 have one `cdc-acm-uart` node.
  - The Corne's places are the centres of the chosen
    `foostan_corne_6col_layout`'s keys. Read back from the ELF with the SDK's
    nm and objdump on 2026-10-27, `lantern_coords` held 42 keys in 168 bytes,
    key 0 at (50, 87) and the thumb key 38 at (598, 358), and `lantern_slots`
    42 zeros.
  - The code of the rail, the slots and the coords (canon t-41g7) left the
    Imprint's images unchanged to the byte, and the gates for a keyboard that
    is not a split (canon t-5tyw, 2026-11-09) the five other targets' images
    and `.config`.
  - The wake is off under `CONFIG_ZMK_SLEEP=y`, which Cyboard's shield sets, so
    the Imprint's right half turns the sleep off (`config/imprint_right.conf`),
    as canon's halves do.
  - `CONFIG_PM_DEVICE=y`, from that same `CONFIG_ZMK_SLEEP=y`, is the Imprint's
    left half's alone. Its zmk.map has `.text.rail_pm_action`.
  - The port needs a CDC ACM node on the device that runs the keymap. The
    dongle's board has one, the Corne's left half and the Reviung41 have their
    overlay's, and the Imprint's left half has none: the dongle covers the port
    there.
  - The effect-next node is on every target, its driver on a central alone.
  - `.config` writes a hex symbol's default as `0`, autoconf.h as `0x0`
    (`CONFIG_LANTERN_EFFECT_COLOUR`).
  - `config/pick_keys.dtsi` binds `&effect 1 0xFF0000`, `&effect_next`,
    `&intro 2 0` and `&tempo 1 0` in a macro never invoked, so the bindings
    compile as a consumer's keymap would write them.
- What a `--kconfig` line adds, on a target without it (the Imprint's left half
  builds no effect):
  - An effect's line adds `CONFIG_LANTERN_EFFECTS=y`, `CONFIG_LANTERN_FRAMES=y`,
    `CONFIG_LANTERN_GEOMETRY=y` for every effect but the layer keys, and
    `CONFIG_LANTERN_EFFECT_DEFAULT_<the first built effect>=y` unless a line
    names another. Without the effect-next driver it adds
    `CONFIG_LANTERN_EFFECT_COLOUR=0` too. In zmk.map it adds the effect's file
    and `hits.c.obj`, the presses that the effects draw.
  - `CONFIG_LANTERN_STAIN=y` adds `CONFIG_LANTERN_THIN_RING=y`, whose file is
    the stain's too, and is the default effect where built.
  - `CONFIG_LANTERN_CROSS_RING=y` on a BLE split asserts `CONFIG_LANTERN_HIT=y`,
    and `CONFIG_LANTERN_LAYER_KEYS=y` asserts `CONFIG_LANTERN_LAYER=y`. Neither
    selects it (zmk-vfx-lantern#97, src/effects/cross_ring.c says why): the hit
    node (`config/hit.dtsi`) and the layer node (`config/layer.dtsi`), on every
    split target, turn them on by themselves.
  - The layer keys depend on `ZMK_SPLIT_BLE`, so on the Reviung41 the line does
    not take and the build fails (scripts/check-conf-taken.sh).
  - `CONFIG_LANTERN_TEMPO=y`, with an effect built, adds
    `CONFIG_LANTERN_TEMPO_DEFAULT=y` and no file of its own: the beats are
    `hits.c`'s, and `tempo.c.obj` is the pick's, on every target.
  - `CONFIG_LANTERN_INTRO_STAR_WAVES=y` adds `CONFIG_LANTERN_FRAMES=y`,
    `CONFIG_LANTERN_GEOMETRY=y`, `star_waves.c.obj` and, in place of the bands'
    line, `CONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=y`.
  - A picture's line, `CONFIG_LANTERN_SOLID=y`, `CONFIG_LANTERN_GRADIENT=y`,
    `CONFIG_LANTERN_SCATTER=y` or `CONFIG_LANTERN_NO_PICTURE=y`, takes the place
    of `CONFIG_LANTERN_BANDS=y`; the gradient adds `CONFIG_LANTERN_GEOMETRY=y`,
    the scatter `CONFIG_LANTERN_SCATTER_MS=10000`. The choice `LANTERN_PICTURE`
    has no line of its own: `--kconfig CONFIG_LANTERN_PICTURE=…` fails the
    build.
- Kconfig merge order, later wins: board defconfig → ZMK `app/prj.conf` → the
  shield's confs → the consumer's `config/<prefix>.conf` files →
  `EXTRA_CONF_FILE` fragments (build.sh: logging, `--kconfig`) → `-DCONFIG_*`.
  Cyboard's `boards/shields/imprint/Kconfig.defconfig` defaults
  `ZMK_RGB_UNDERGLOW=y` for every target in the manifest: the consumer's conf
  must say `=n` (`src/keys.c` asserts it on a half).
- ZMK tracks `main` and Cyboard's module `zephyr-4.1`, as canon does (its
  CLAUDE.md says why); the weekly run of `build.yml` warns early of an
  upstream break.
- Against canon's exact tree (its ZMK pin and patches): CI builds canon's
  `imprint_dongle` on a pull request (the CI item, below). Its halves are built
  by hand, with canon's `./scripts/build-zmk.sh imprint --module <this checkout>`
  (canon #267, 2026-10-19): the images carry `-lantern` and a stamp of canon's
  pinned inputs plus that variant, which `dongle.py check` reports as `debug`.
- The tool's tests, `python3 -m unittest discover tools`
  ([tools/test_lantern_port.py](tools/test_lantern_port.py)): a
  pseudo-terminal in the port's place with a thread fed as `src/port.c`'s
  `feed()` is, LINE_LIMIT and the overflow included (the tests compute
  LINE_LIMIT from `src/port.c`'s macros and the picks' tables, and fail where
  they cannot read one; the prelude dropping a
  leftover set, the reply found among a logging image's lines, the stale
  output read away, `not ready` asked again and a vanished device looked
  for again within `--wait`, the exit codes), ioreg's plist and a sysfs tree
  as fixtures, and one listing of the runner's own ports; no port of the
  machine is opened. The pty is set raw by the test before the device's
  side writes, or its echo would come back as the host's line, and the
  device's thread reads through a select with a timeout, never a blocking
  read: on macOS a close of the master waits for a read blocked on it, and
  a failing test hung the suite that way once (the refutation above).
  `.github/workflows/tools-test.yml` runs them on the Ubuntu runner's
  python3 and the macOS runner's `/usr/bin/python3` (the 3.9 floor) on a
  change under `tools/` or to the port's sources (its paths), with a
  ten-minute limit.
- The host harness, [scripts/harness/run.sh](scripts/harness/run.sh): the
  module's real sources over stubbed Zephyr and ZMK, compiled with clang on
  macOS or Linux, each program checking what it draws or sends. Its header
  lists the steps, what a new effect, intro or picture needs in the harness,
  and where the outputs go (a directory a checkout, one run at a time).
  - A change under `src/` or `scripts/harness/` runs `./scripts/harness/run.sh`
    before the Docker check builds (exit 0: every step passed). Every `.c` file
    under `src/` is compiled by a step.
  - `.github/workflows/harness.yml` runs every step but `equiv` on a pull
    request or a push to main that changes either. It is no required check,
    because a pull request outside those paths starts no run.
  - A change to the engine, an effect or an intro that must not move a pixel
    also runs `run.sh equiv [REF]`: REF's `src/` (default: the merge base with
    `origin/main`) and this tree's under one program, their frames compared to
    the byte, once a picture. An effect or an intro that REF has no file for is
    left out of both trees and named, so a pull request that adds one can show
    that the others did not move. `CONFIG_LANTERN_BRIGHTNESS` is 17 there, one
    above the picture's 16, so that a level taken for the other shows. It
    compiles neither the rail rule nor the split's sources (`src/layer.c`,
    `src/hit.c`, `src/relay.c`, `src/latency.c`): the `policy`, `central` and
    `link` steps check those.
  - Two keyboards stand behind the engine's steps: canon's halves, and a ten-key
    one whose keys' places come from a physical layout, built with `slots` and
    without. The `port` step has a keyboard that is not a split, a split central
    without key LEDs and a split half.
  - What the engine does for every effect (the cap, a frame shared with the
    crossing ring, a change of the pick, the blank, the wrap of a hit's time) is
    `harness_engine.c`'s, over a table of the effects. The `effects` step fails
    until a new effect has its line there.
  - The flags are written out, so no step sees a Kconfig gate: the check builds
    do.
  - On 2026-11-09 each of 13 mutants of the port step's sources failed it: a
    send left to the split central, the event's source unguarded, no settings
    gate, no repaint, no clearing of the effects, a resend at once or at a report
    of 0, an unchanged palette saved, the next key's colour dropped, the next key
    over the whole table where the keyboard builds effects, which an Opus review
    found its first checks blind to, two intros taken, the pairs' packing. Since
    zmk-vfx-lantern#101 a report of 0 asks for a resend, and a mutant that sends
    none at 0 fails the step (2026-12-24).
- CI: `build.yml` → the local reusable `zmk-build.yml` (it says why not ZMK's).
  Keep the job id `build` and the job name: they form the required checks
  `build / Build (<board>, <shield>)`.
  - **A line of `config/` that does not take fails the build**, in CI and in
    `scripts/build.sh`, a `--kconfig` line there too. Kconfig only warns (`was
    assigned the value`) and Zephyr builds on, as 8428682's Reviung41 did
    without its `CONFIG_LANTERN_PORT` (canon t-5tyw, 2026-11-09).
    [scripts/check-conf-taken.sh](scripts/check-conf-taken.sh) unfolds the
    warning first, which kconfig.py folds at 100 columns. A line-by-line read
    missed it: with `CONFIG_LANTERN_LAYER_KEYS=y` the Reviung41 was green on
    2026-12-23 (run 51250127438), and red with the script (run 51255034150). A
    warning about a symbol that no line of `config/` sets passes: both right
    halves' boards set a `ZMK_USB=y` that a peripheral refuses.
  - A pull request to main or a push to main that changes no file the build
    reads runs those jobs with their steps skipped: `scripts/build-scope.sh`
    lists such files in `unread()` and builds for anything else (its header says
    how an entry is measured; `tests/build-scope.test.sh` is its table, which
    `build-scope-test.yml` runs). A script, a workflow or an action that a step
    of the build job comes to call leaves that list in the same pull request.
  - On a pull request each of those jobs also builds the base branch's image in
    the same place, and says in its summary and its log how the two compare:
    byte-identical, or the change in FLASH and RAM. That shows that a comment or
    a refactoring moves no image, in place of two builds by hand. The API gives
    no summary: `gh run view <run> --log | grep '\*\*'` prints the lines. The
    step never turns the job red.
  - The job `Build (akira-toriyama/canon, imprint_dongle)` builds canon's main
    with this checkout in place of its pin, on a pull request that changes a
    file the build reads and on a manual run. It is no required check: a change
    that canon has to follow stays red until canon's main has its half.
  - `shellcheck.yml`; the fleet gates. `release.yml` keeps a rolling draft
    release of the notes alone (glyph's reusable, verdict-only: the module ships
    no image), tagged when published by hand; consumers still pin a commit.
- The consumer's shape under ZMK's own CI is
  [zmk-config-lantern-check](https://github.com/akira-toriyama/zmk-config-lantern-check)
  (canon t-c95r, 2026-11-08): a fork of ZMK's `unified-zmk-config-template`
  with README's manifest (ZMK `main`, this module pinned by commit), the
  Corne's overlays and confs written from README's snippets, and the
  template's `build.yml` pointed at `build-user-config.yml@main`. A fork on
  purpose: the fleet's fleet-sync and repo-settings-sync fan out to every
  non-fork repository of the owner and would put the fleet's gates (zizmor's
  hash-pinning, which a `@main` reusable fails) on a repository meant to
  look like any user's; Actions on a fork are off until enabled, which
  `gh api -X PUT repos/<owner>/<repo>/actions/permissions -F enabled=true`
  did. Its pin is bumped by hand when README's least changes, never on each
  merge here (its build is the proof that the recipe builds, not a gate).
  README's zmk#3522 caveat says the fix zmk#3556 is open: true on
  2026-11-08; when it merges, the caveat goes, with The one consumer's clause
  on canon's patch, and canon's patch with it (canon's
  `patches/zmk/README.md`).

## Invariants

- **With a `lantern,rail` node, never give the LED rail back to ZMK's
  `ext_power` driver**: the consumer's EXT_POWER node stays `status =
  "disabled"`. The driver turns the rail on at init and restores a stored
  `ext_power/state/EXT_POWER` at settings load (a stored off kept canon's
  left half dark, 2026-10-19), and with `CONFIG_ZMK_SLEEP=n` nothing turns
  the rail off again. The module drives the node's `gpios` itself
  (`CONFIG_LANTERN_RAIL`, on by default with the node); the hog holds the
  pin low from POST_KERNEL until it does.
  - The node is a device too, with a PM action under `CONFIG_PM_DEVICE`
    (`rail_pm_action()` in `src/on_usb_power.c`). ZMK suspends every device
    before it powers the SoC off, at a soft off and at `CONFIG_ZMK_SLEEP`'s
    sleep, and the rail drops there; without the action the SoC could stop with
    the rail on. The header's "The power-off" has the cases.
  - The pin is configured in `lantern_init()` (SYS_INIT, APPLICATION), not by an
    init of the device: Zephyr refuses a device init at APPLICATION
    (`Z_DEVICE_CHECK_INIT_LEVEL`).
  - **Without the node the rule runs the same machine with a rail that is
    nowhere** (`rail_set()` does nothing, the settle is 0 ms; canon t-41g7): the
    supply is the board's, ZMK's `ext_power` driver's or always on, and dark is
    the black frame. LEDs that cannot be unpowered lose the saving. Where the
    supply is the `ext_power` driver's, an off that it saved is restored at
    boot, and the module then paints LEDs without power: README's Nothing lights
    has the symptom and the cures.
- **ZMK's underglow stays off on a half (`CONFIG_ZMK_RGB_UNDERGLOW=n`, asserted
  in `src/keys.c`): the module is the strip's one writer.** `rgb_underglow.c`
  repaints every LED with its one colour and effect at each 50 ms tick while
  on, and saves and restores its on/colour state across boots, so a per-LED
  picture cannot share the strip with it (up to 2406809 the module lit the
  LEDs through it and overrode that saved state at every boot). With it off
  a frame is written only when something changed, from one work item on ZMK's
  low priority work queue (`src/keys.c`); `&rgb_ug` keys have no driver and
  do nothing.
- **The first evaluation runs from the settings commit handler (commit priority
  1), never from SYS_INIT**: `settings_load()` (ZMK `app/src/main.c`) runs
  after every init level and restores the palette in its set phase, so a boot
  light started from the commit phase paints the palette's picture; from
  SYS_INIT it would paint white and the palette's own commit would have to
  repaint. The frame reads the palette's atomics when it is composed, so the
  order of the two commit handlers does not matter.
- **All rail state lives on the system work queue** (the USB and activity
  events, the steps, the first evaluation); a new entry point submits work
  there, never touches the state. **The picture is composed and written on
  ZMK's low priority work queue** (`src/keys.c`: one work item, the wanted
  state an atomic, two submissions coalesce): `led_strip_update_rgb()` blocks
  for the SPI transfer and stays off the system work queue, where ZMK
  processes key events, and off the Bluetooth receive queue, where a half
  runs the palette behavior. Callers say lit, dark or changed, and when the
  boot light lasts (`lantern_keys_boot_light()`, which the intros build,
  `CONFIG_LANTERN_INTROS`: told on, it resolves the pick, starts the intro
  and returns its length), and never touch a pixel. The boot light opens at
  boot and when USB power arrives (`src/on_usb_power.c`'s listener, on the
  system work queue with the rest of the rail state) and lasts the picked
  intro's length; a moving intro's script asserts it fits its length
  (`src/intros/star_waves.c`). **The
  countdown's clock and tick live on the system work queue**
  too (`src/keys.c`: the time of the half's last key, a delayable work item
  that computes the stage and arms itself for the next boundary; the stage
  crosses to the painter as one atomic), so the light, the blank and the
  boot light are system work queue calls, the refresh any thread's.
- **The idle timeout is ZMK's `CONFIG_ZMK_IDLE_TIMEOUT`, set by the consumer,
  and the dark is ZMK's idle state, or the wake's end (below)**: it already
  counts a half's keys, sensors and pointing input.
  - The countdown (`CONFIG_LANTERN_COUNTDOWN`) changes the picture every
    `CONFIG_LANTERN_COUNTDOWN_STAGE_MS` (10 s) from a clock of its own, since ZMK
    keeps the time of its last input to itself. The clock counts the half's own
    keys, while dark too; a split central gets the other half's position events
    as well and leaves them out.
  - A light does not restart that clock: a cable plugged into a half that typed a
    while ago lights the stage its keys say (Opus review 2026-10-20). Past the
    idle timeout it does, the sign that something this clock does not count lit
    the half: a sensor or pointing input (canon t-gsm2: the Imprint's trackballs
    are unused), or the other half's key, through ZMK's activity on a split
    central and through the wake on a peripheral.
  - Up to 750f413 a stage was the timeout over the colour count, and the last
    colour held until the dark; the user chose the ten-second cycle on hardware
    (t-x82q).
  - A cable plugged into an idle half plays the boot light's intro and goes dark
    at its end, a timed light that needs no idle event. It lights nothing else
    until its next key or the other half's (the wake), by design (the source says
    why).
- **The one input of the rule that is the module's own is the wake**
  (`CONFIG_LANTERN_WAKE_ON_HIT`, canon t-6ttk, 2026-10-28; the research of
  2026-10-20 had deferred it, the user chose it).
  - The reason: a key press of another half, which the central relays as the hit,
    is no input to ZMK on a peripheral. The command handler raises no event, and
    a fake position or sensor event would go to the central as a key. So a half
    dark for idle never lit at the other half's keys, and an effect that crosses
    the split stopped there after the idle timeout (canon's five minutes).
  - The rule keeps the half in use for the idle timeout from the last relayed
    press, on a clock of its own (`src/on_usb_power.c`): one atomic that the hit
    handler writes from the Bluetooth receive queue, and one delayable item on
    the system work queue that re-reads it at each run, so no press is lost to a
    reschedule. ZMK's activity stays IDLE meanwhile, and its battery sampling
    paused.
  - The waking press itself, own or relayed, draws no effect: `src/keys.c` drops
    a press while dark, and the light follows, after the rail's settle where
    there is one. The next press draws.
  - It is off under `CONFIG_ZMK_SLEEP` (Kconfig), where ZMK powers the SoC off in
    the work item that raises SLEEP. That can be before the black frame is out,
    and LEDs whose supply neither a `lantern,rail` node nor ZMK's `ext_power`
    driver switches would keep their picture in System OFF.
  - Cyboard's stock Imprint halves have sleep on. The Imprint's right check build
    turns it off (`config/imprint_right.conf`), as canon does on its halves, so
    that half builds the wake, as the Corne's right half does.
- A target without a `lantern,keys` node builds none of the painting
  (`CONFIG_LANTERN_KEYS` depends on `DT_HAS_LANTERN_KEYS_ENABLED`) and none of
  the rule (`CONFIG_LANTERN_ON_USB_POWER` depends on `LANTERN_KEYS`: the rule
  has nothing to show without the picture), the rail only with its node
  (`CONFIG_LANTERN_RAIL` depends on `DT_HAS_LANTERN_RAIL_ENABLED`); one
  without a `lantern,behavior-palette` node (canon's Prospector Dongle) none
  of the palette. At most one node of each per target (BUILD_ASSERT).
- **`positions` and `chain-length` are the consumer's measurement, `slots` its
  bands, `coords` its geometry; the key count is ZMK's**: `src/frame.h`'s
  `KEY_COUNT` is `ZMK_KEYMAP_LEN` (the longest physical layout's map where
  the keyboard has layouts, else the chosen matrix transform's: a Corne
  consumer who chooses the 5-column layout still writes 42 slots), never a
  table's length. `src/board.c` asserts the lengths (`slots` as many as the
  keymap where given, `coords` twice that where given) and the ranges (a
  position below the key count, a slot below `LANTERN_PALETTE_SLOTS`, a
  coordinate at most 30000 so that a squared distance fits 32 bits), and
  `src/keys.c` that `positions` has as many entries as the strip's
  `chain-length`. Nothing asserts the order or the places: a wrong
  order paints the right colours on the wrong keys, a wrong table a ring that
  is round in the matrix and not on the board, which only the hardware shows
  (canon t-69g7 took Cyboard's own chain order, its QMK firmware's LED map,
  and saw the bands right on both halves, the order within a band
  unmeasured; the coords are imprint.json times 100). Without `slots` every key is slot 0 (one colour
  in the bands, the crossing ring and the beams); without `coords`, where
  something measures the board (`CONFIG_LANTERN_GEOMETRY`), the keyboard's
  chosen `zmk,physical-layout` (else its first) places the keys, each at
  its centre in the layout's hundredths of a key unit, a rotated key as if
  unrotated, at build time from the devicetree (`LISTIFY` over the layout's
  `keys`, never ZMK's runtime selection: a layout switched by ZMK Studio
  keeps the chosen one's places, canon t-41g7); the board is measured over
  the layout's keys (`BOARD_KEYS`), `ZMK_KEYMAP_LEN` may run longer (a
  longer layout of the same keyboard), and `positions` must name the
  layout's keys (asserted). A keyboard with neither fails the build where
  something measures the board. The driver sends and buffers the whole
  `chain-length` at every frame (Cyboard's overlay says 150, a placeholder),
  so the consumer sets the real count.
- **The palette's node is named `palette` on every device of a split, and the
  two parameters of an invocation are a wire format**: ZMK's split transport
  carries a behavior by its node name (at most 8 characters: the Bluetooth
  payload's `ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN` is 9 with the terminator;
  `src/node_name.h` asserts it at build time, and a new behavior that is sent to
  the halves calls its `LANTERN_ASSERT_NODE_NAME(DT_DRV_INST(0))` once) and
  param1/param2, so the central and the halves must agree on the name and on
  the packing (`src/palette.c`: param1 = pair << 24 | the first slot's
  0xRRGGBB, param2 = the second's). A change to either is a change on every
  device at once (canon flashes all four targets at a pin bump). **The hit's
  node is named `hit` on every device, its invocation a wire format too**
  (`src/hit.c`: param1 = the key position, param2 = 0, press only): the
  central sends it with `zmk_split_central_invoke_behavior()` from the
  relay's work queue (`src/relay.c`), never the system work queue (a put
  into ZMK's run queue waits up to 100 ms or more when it is full, and the
  system work queue carries the host's Bluetooth TX and the halves' key
  events), and only to a half whose link is at peripheral latency 0, the
  sign of USB power (`src/latency.c`); a half on battery gets nothing.
  **The layer's node is named `layer` on every device, its invocations a
  wire format too** (`src/layer.h`: a state in chunks of 61 key positions,
  the chunk's number in the event position's low 7 bits and the last chunk
  marked by its top bit, a byte on the wire; param1 the chunk's first 32
  positions, param2's low 29 bits the rest and its top 3 the palette slot;
  zeros for no layer; press only, a state's chunks in order, the half taking
  it whole at the marked one and keeping the chunks its own keymap holds, so
  the devices' keymaps may count other chunks, say a 58-key central's one
  against a 76-key half's two (only the host harness counts them apart: the
  module's check build has the stock dongle's 82 key positions and its
  halves' 76, two chunks either way)): the central
  computes it from the keymap (the shown layer's bindings that are neither
  `&none` nor `&trans` nor the default layer's) and the node's `layers`
  pairs, which only the central reads (asserted there, optional on a half),
  and sends it from the relay's queue to the halves at latency 0, when it
  changes, a layer coming into view after a settle of 60 ms that nothing
  cuts short (Opus reviews 2026-10-28, three rounds: a run reads the layers
  once and sends only if the listener has heard them, no settle is pending
  and no run is queued since its read, so neither a settle armed nor a
  release made around the read sends a layer outside its settle, whatever
  the order of `zmk_layer_state_changed`'s subscribers, canon's vkey
  listener among them, which can block; a half's latency-0 resend waits for
  a pending settle), once a second after boot, and when a half's link comes to
  latency 0 (Zephyr's `le_param_updated` on the central); a half drops it
  when its link or its USB power goes (ZMK's USB event, which the half's
  drop of what arrives meanwhile follows too) and takes none on battery. On
  a half the behavior runs on
  the Bluetooth receive work queue, the link's end and the USB event on the
  system work queue (Zephyr's conn.c reports a disconnection from its
  deferred work there), all cooperative, so the store's writers never
  interleave. Nothing of it is in the settings or in the resends of the
  battery reports. **The picks' nodes are named `effect`, `intro` and
  `tempo` on every device, their invocations wire formats too** (`src/pick.c`
  for the three: param1 = the pick, a mask of `src/effect.h`'s,
  `src/intro.h`'s or `src/tempo.h`'s bits, param2 = the effect's colour, the
  intro's and the tempo's 0; the release does nothing, a key's too),
  **and so are the bits and the names of `LANTERN_EFFECT_LIST`,
  `LANTERN_INTRO_LIST` and `LANTERN_TEMPO_LIST`** (the settings values, the
  port's words, canon's `dongle.py effect`, `intro` and `tempo`): never
  renumber or rename a line; a new intro is a line appended, a new effect a
  line that takes the next free bit (never 7 or 9, below) and goes above
  the layer keys, which stay the table's last line (`src/effect.h`). The effect's param2 is the colour (`0xRRGGBB`, 0 for the palette's
  colours; stored after the mask under `lantern/effect/mask`, one value, so
  a power loss never leaves a mask with another pick's colour; the mask
  alone, from an image before the colour, reads as colour 0), the intro's
  and the tempo's are 0. A key of the central's
  keymap may bind `&effect <mask> <colour>`, `&intro <mask> 0` and
  `&tempo <mask> 0` (ZMK runs the keymap on the central and carries a
  GLOBAL behavior to every half before running it there,
  `app/src/behavior.c`) and `&effect_next` (`src/effect_next.c`,
  `BEHAVIOR_LOCALITY_CENTRAL`: never carried over the split, so its node's
  name is free of the 8 characters; it computes the next bit of the stored
  pick over the effects this central builds, or the whole table where it
  builds none, and sends it through `lantern_effect_send()`); canon's keymap
  binds none of them, and none is verified on hardware (the check build's
  `config/pick_keys.dtsi` compiles the four bindings). The hits and the layer's
  states share the run queue with the palette: a lit half that vanishes
  keeps its link for the supervision timeout, and what is relayed to it
  meanwhile can fill the queue (`src/hit.c`'s header). The slot of a link
  comes from ZMK's `peripheral_slot_index_for_conn()`, declared in
  `src/relay.c` since ZMK has no header for it: a rename or a static there
  fails the link, loudly, a changed signature silently (C links by name).
  Bits 7 and 9 of `LANTERN_EFFECT_LIST` are no effect's and never will be
  any line's: canon t-6ttk's
  trial of an effect that never reached main had 7 (2026-10-27), and the
  footprints, dropped for the heatmap the day they reached main
  (2026-11-02), had 9; a device that ran either may hold it in its
  settings. A half notes a relayed
  press from the Bluetooth receive queue (`lantern_keys_hit()`:
  `src/hits.c`'s ring advances by compare-and-set, so any of ZMK's
  cooperative threads may note; `keys.h` lists the hit among the callers)
  and never moves the countdown's clock with it. With the hit built, the
  beams, the thin ring, the disc, the water and the dart draw the other
  half's presses too, and the disc's life covers the whole board
  (`disc_life()`), not a half.
- **Every palette change goes through the behavior**, on the central too: the
  port only parses and replies (`lantern_palette_send()`, which clears the
  slots it is not given), and the central stores its copy by the same handler
  the halves run. The handler repaints the key LEDs when a pair changed, only
  while they are lit; at boot the first frame reads the palette itself. A
  black slot other than 0 paints slot 0; a grey or black slot 0 paints white.
- **The central's run queue holds a whole palette and every pick for every
  half at once** (`CONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_QUEUE_SIZE` at least
  six invocations a half with the three picks, 12 for two halves, asserted in
  `src/pick.c`; `src/palette.c` asserts the palette's three alone): a set
  from the port queues every half's three in one go, ZMK's own thread
  drains them with one GATT write each, and a put into a full queue waits
  up to 100 ms for the drain and then drops the oldest queued command. With
  ZMK's 5, a drain stalled by a half that stopped acknowledging would cost
  the first half's slots 0-1, the ones seen; with the palette fitting, a
  set never waits and a stall drops only what was queued before it (the
  source header; on an idle link 5 drops nothing either). A change of
  `LANTERN_PALETTE_SLOTS` moves the requirement and the settings value's
  size, which a device flashed across it ignores until the host sends again.
- **The resends ride on the halves' battery reports**
  (`zmk_peripheral_battery_state_changed`, hence the asserted
  `CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING`): ZMK's split central
  raises no event of its own for a half's connection, and the report after a
  (re)connection is the one signal it does raise. A report of 0 counts as any
  other: ZMK sends 0 at a disconnection and for an empty battery alike, and
  drops what is sent to a half that is gone (one "Source not connected" line an
  invocation in the central's log). The palette's and the
  picks' sends each wait a second for the discovery to finish; a half saves
  only a changed palette or pick.
- **A pick picks among what is built, and never hides what the host sent**
  (`src/pick.c`, the mechanism; `src/effect.c`, `src/intro.c` and
  `src/tempo.c`, the instances): a half draws the effects' pick's bits its image builds, every
  one over the last, and the default (`LANTERN_EFFECT_DEFAULT`, one built
  effect, asserted; without a conf line the stain when built, else the first
  built in the choice's order) when no pick is stored or none of its bits is
  built; it plays the first built bit of the intro's pick in the table's
  order, else the choice `LANTERN_INTRO_DEFAULT` (without a conf line the
  star waves when built, else the bands); where it builds the tempo, it runs
  it as the tempo's pick says (on when both states are in it, as a key's
  `&tempo 3 0` leaves), and with no pick stored or neither state in it as
  `CONFIG_LANTERN_TEMPO_DEFAULT` says; a device stores the host's bits as
  sent, bits its table does not know included (a newer image's), so the port
  answers the pick as made with the names it knows (`effect none`, `intro
  none` or `tempo none` when it knows none: a bare word would be an ask, and an echoing host
  would loop) and an image flashed with more shows it. Refused, on every
  device and with nothing stored: an empty pick, and a colour above
  `0xFFFFFF` (the argument's range is wire format too, unlike the mask's
  bits: a wider one from a newer central would drop the whole pick here);
  ignored at load: a stored value of another size, an empty mask, a colour
  above the range. The central's port refuses the intro's pick with two
  bits (`one intro at a time`) and the tempo's with both (`on or off, not
  both`; the check is `lantern_pick_send()`'s, so a key's binding is
  stored as pressed). A
  failed save is logged, not retried: the next change
  saves, and until then a boot returns to the previous pick, whole (as the
  mask before the colour). A change of the effects' pick clears the hits
  (`lantern_keys_effect_changed()`) and the stain's dye (the frame compares
  the pick and the colour it drew), never the palette; a change of the
  intro's pick does nothing until the next boot light, which reads it, and
  of the tempo's until the next frame. The
  stain's bit draws the thin ring with the dye, the thin ring's the ring
  alone. **The pick's colour reaches every effect as the shades it draws
  from** (`src/keys.c`: with a colour, `effect_shades` is that one colour
  alone, at the picture's level for the stain's dye, handed to the entries'
  `picture` and `draw` in place of the frame's shades, which the picture
  keeps; with 0, the frame's shades, so the colour-less frames are the old
  ones): an effect never reads the colour itself, and a new effect needs
  nothing for it. Without a pick the colour is `CONFIG_LANTERN_EFFECT_COLOUR`
  (default 0).
- The port (`src/port.c`) is the central's, the device where the keymap
  runs, as are the sends it calls (`src/pick.c`, `src/palette.c`) and the
  effect-next key: `!ZMK_SPLIT || ZMK_SPLIT_ROLE_CENTRAL`, ZMK's own form
  (its `app/src/studio/Kconfig`, `app/src/pm.c`), in Kconfig and C alike.
  The resends stay a split central's (`ZMK_SPLIT_ROLE_CENTRAL`,
  `src/send.h`), and ZMK's binding event has a source only on a split
  (`src/local_event.h`, which makes the event for the palette, the picks, the
  hit and the layer).
  - It reads every word (the palette's, the picks') in one file because a device
    keeps one UART callback, and never touches the port's rate: 1200 baud is
    zmk-vfx-beacon's bootloader entry, 2400 its screen dump, both the CDC
    driver's rate callback. This file is the UART interrupt callback, which
    nothing else in a canon image sets.
  - ZMK Studio over USB sets that callback too, at POST_KERNEL, and the port at
    APPLICATION would replace it. So `CONFIG_LANTERN_PORT` is off by default with
    `CONFIG_ZMK_STUDIO_TRANSPORT_UART`, and `ports[]` leaves the chosen
    `zmk,studio-rpc-uart` out. Built on 2026-12-24, not run on hardware: with
    Studio the Corne's left half defaults to no port, and with
    `CONFIG_LANTERN_PORT=y` reads its overlay's alone; the Imprint's left half,
    whose one CDC ACM port is Studio's, stops at a BUILD_ASSERT.
  - **The callback runs on the USB device work queue (1 KiB of stack) and only
    collects bytes**: a complete line goes through a message queue to the
    system work queue, where the parse, the behavior and the reply run (Opus
    review 2026-10-19: the behavior path's frames do not fit the USB queue's
    stack with margin).
  - The words are one table, `words[]`. A fourth pick adds its row there, its
    count to `LINE_LIMIT`, and its names to the length checks (`NAME_FITS_`, and
    `UNKNOWN_FITS_` where an error lists them).
  - Replies are never commands: a line shaped like a reply is ignored, so an
    echoing host cannot start a loop. Before the settings have loaded, a command
    or an ask gets the error `not ready`: the port has a settings commit handler
    of its own (`lantern/port`, no key), and `handle()` refuses until it has run.
- **The steps for a new effect are in `src/effect.h`'s header, the contract of
  its entry in `src/frame.h`'s**: a line never changes its bit or name, and
  `src/keys.c` never changes for an effect. A new effect adds its row to README's
  effects table too (`#the-effects-table`), the only list of the effects' names
  and masks in README. The beams and the heatmap are the lives without a board
  term: the beams' fade answers to the gap between the halves, and the heatmap's
  is its hottest key's cooling.
- **The steps for a new intro are in `src/intro.h`'s header, the contract of its
  entry in `src/frame.h`'s**: neither `src/keys.c` nor `src/on_usb_power.c`
  changes for an intro. No intro built (`CONFIG_LANTERN_INTRO_BANDS=n` and no
  other) is no boot light.
- **An init that reads the board's measure calls `lantern_board_measure()`
  itself** (`src/board.c`, declared in `src/frame.h`), as the star waves'
  `depth_init()` does: the linker orders the inits of one priority, so the
  board's own (`board_init()`) may run later.
- **An effect never dims the picture, and a frame draws at most CAP**
  (`src/keys.c`): an effect pulls an LED from the picture toward its colour,
  and the cap takes any excess out of the effects' brightening alone. CAP is
  the white picture plus two keys white at full scale (`CAP_KEYS`), about
  380 mA by estimate: a cap at the white picture alone left a white or grey
  band no room (Opus review, 2026-10-20). The cap counts from
  `CONFIG_LANTERN_BRIGHTNESS`; the picture's own brightness,
  `CONFIG_LANTERN_PICTURE_BRIGHTNESS`, is at most that (Kconfig's range and
  a BUILD_ASSERT), since a brighter still picture could pass the cap and
  leave the room negative. An effect goes to full scale
  because twice the picture's brightness was not seen under the keycaps on
  hardware (canon t-6ttk, 2026-10-21, the press glow, since dropped). The
  intro draws under the same cap,
  over a black picture (the timer and the cap are `CONFIG_LANTERN_FRAMES`'s,
  which the effects' engine and the intro select). Effects and the intro
  run on ZMK's low priority queue, whose 768-byte stack ZMK's battery
  sampling shares and no MPU guard protects on a half: integers only (the
  effects' distances and the intro's depths through an integer square
  root), and anything large static. A hit carries the press's number (mod 60, a multiple of every
  shade count) so that an effect can give each press the palette's next
  shade without skipping one at the wrap. **The stain's dye is the frame
  thread's alone** (`stains[]`, written where the ring is drawn, applied to
  the picture before the effects, cleared when the stage or the pick moves
  and at a blank): nothing else reads or writes it. **The scatter's throw runs on the
  low priority queue too** (`scatter_work`, a delayable item the light arms
  and that re-arms itself while lit; the blank cancels nothing, since a
  cancel racing the light's re-arm could leave it neither queued nor timed,
  Opus review 2026-10-21; a tick that finds the LEDs dark just returns), so
  the frame never reads a half-thrown table; the light's throw normally
  queues ahead of the light's frame, behind one still queued from a blank
  just before.
- **The split link's latency is the half's rule, never ZMK's `PREF_*` on a
  half** (`src/latency.c`): those symbols exist on a central only, so the
  battery latency is the one the link had at connection. A request may be a
  synchronous HCI command and runs on the module's own work queue, never the
  system work queue. On USB the half gives up after a few refused requests
  (latency 0 is a nicety); on battery it keeps asking until the link agrees,
  since a half left at latency 0 on battery listens at every event. A
  request Zephyr holds through a connection's first 5 s is asked over when
  the power changes meanwhile.
- Remove or rename a Kconfig symbol together with the canon change that stops
  setting it: Kconfig aborts on an assignment to an undefined symbol (the
  five `CONFIG_ZMK_RGB_UNDERGLOW_*` lines the halves carried up to 2406809
  left canon's confs with the switch to `src/keys.c`; `CONFIG_LANTERN_BOOT_LIGHT_MS`
  went with the intros' table, canon t-qvgv). A symbol that keeps its name and
  changes its meaning only warns: `CONFIG_LANTERN_INTRO=y` meant the show up
  to that change and means the pick since, so an old line builds the bands
  alone, with a Kconfig warning where the node is missing.
- **What the consumer's text leaves here** (moved out of Kconfig help, the
  bindings and README, canon t-e5pa, 2026-11-10). The defaults' reasons:
  `CONFIG_LANTERN_BRIGHTNESS`'s 16 is what ZMK's underglow drove on canon's
  halves before the module painted the strip, Cyboard's stock brightness 25
  scaled into its 5 to 50 (zmk-keyboards'
  `boards/shields/imprint/Kconfig.defconfig`); the rail's, a canon half of
  29 LEDs at rest drew 10-18 mA with it on and 0.79 mA off (2026-09-15, canon
  #207); `lantern,rail`'s `settle-ms` default 100 is the Cyboard
  assimilator-bt board's `init-delay-ms`; the star waves' red, blue and green
  are the user's pick, after Pokémon's first games (canon t-5v1f, t-ky8x);
  the countdown's ten seconds a picture is the user's choice on hardware, a
  minute a colour, the colours running out at the idle timeout, having read
  as still (2026-10-20, canon t-x82q); the stain as the default effect where
  it is built is an Opus review's (2026-10-26). canon t-skdt tried
  `CONFIG_LANTERN_PICTURE_BRIGHTNESS` at half under the disc and the pictures
  one image at a time, chose the no picture, and gave the scatter its ten
  seconds and `scatter-weights` 50 20 10 5 5 0 (the user's shares of
  2026-10-21). canon's lines, which its config holds: the no picture with
  `CONFIG_LANTERN_COUNTDOWN=n` (t-skdt), `CONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=y`
  (t-qvgv) and `CONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=y` (t-5hqx) on both
  halves, `CONFIG_ZMK_IDLE_TIMEOUT=300000`, five bands, slots 0..4 from left
  to right, `positions` in Cyboard's own chain order (t-69g7, above), `coords`
  from its `imprint.json`, keymap-drawer's physical layout, times 100 (each
  key's top left corner: every key is one unit and none is rotated, so the
  offset to the centres is the same), no conf colours (its host hands the
  day's palette, t-0967), no pick keys in its keymap (its host picks), and
  its `scripts/dongle.py palette` (t-k9e9), `effect` (t-5hqx: its daily run
  changes the effect of the day without a flash), `intro` (t-qvgv) and
  `tempo` (t-6ttk) as the host. On its board (58 keys, the farthest two 16.8
  units apart) the crossing ring lives its design's 1.6 s, the board's own
  crossing taking 1.48 s (computed from `imprint.json` and
  `src/effects/cross_ring.c`,
  2026-11-10), and the thumb clusters, half a unit off the bottom row and the
  inner column, are the beams' two rows of three and three columns of two a
  half, the two clusters sharing their rows.
- **What the code's comments leave here** (moved out of `src/` and
  `scripts/harness/` by zmk-vfx-lantern#104, 2026-12-24): the user's choices,
  what was measured, and the defects behind a number.
  - The user's choices: the boot light plays under the no picture too
    (2026-10-19, canon t-6ttk), and when a cable is plugged in (canon t-5v1f).
    The star waves' first script ended in a white burst and a rainbow, which the
    user took out on 2026-10-22 for having nothing to do with red, blue and green;
    the stars' white heads went on 2026-10-27 (canon t-ky8x), the day the flow
    came, more scenes at the same pace (canon t-x46t).
  - `src/hits.c`: the ring went from 8 hits to 16, since 8 held five presses a
    second under the crossing ring (2026-10-26, kept on 2026-11-02, canon t-gwsw).
    A hit cleared by the longest built life alone read as a new press 262 s later
    (2026-10-26), and beats kept in 18 bits did the same, the tempo running 1.5
    times as fast (2026-11-02; they are 32 bits now).
  - `src/effects/`: the disc's life was too short, and a far key went black in the
    middle of its fade (2026-10-26). The water's wave went from two key units to
    three, since two read as a blinking checkerboard (2026-10-26). The heatmap's
    first version kept the newest number it had counted, and missed presses
    (2026-11-02); that a half warms by its own keys alone is the design's choice
    (2026-10-28, canon t-6ttk).
  - `src/on_usb_power.c`: a cable pulled and plugged within the settle let the
    first frame out before the LEDs' supply was up (2026-10-21, canon t-gwsw).
  - Read from the disassembly, not measured on a device: the square roots of a
    frame took about 0.7 ms with 8 hits (2026-10-21; with 16 unmeasured), a
    latency request about 0.7 KB of stack (2026-10-20), and `intro_led()`'s locals
    24 bytes in the star waves' first script and 40 in the second.
  - Read from ZMK 4dd95d78's sources on 2026-10-19: with a run queue of 5 the
    first half's slots 0-1 are the ones dropped. That a palette may be lost at all
    is canon's choice (t-0967), and the hit's and the crossing ring's (t-6ttk).
- Hardware verification is canon's: flash with canon's `scripts/flash-dongle.sh
  imprint_left` / `imprint_right` (a data cable, USB power), read a `--logging`
  image's lines with its `dongle.py log`, set and ask the palette with its
  `dongle.py palette` and the picks with its `dongle.py effect`, `intro` and
  `tempo` (or with `tools/lantern_port.py --name "Imprint Dongle" <word> ...`,
  which on 2026-11-08 asked canon's Imprint Dongle, its pinned image of
  f29e307, its three picks (`intro none`, `tempo none`, `effect thin-ring`),
  before and after the prelude was added, got `effect error: no such effect
  (the names: effect?)` for a made-up name (the reply lists the names since
  zmk-vfx-lantern#99), exit 1, exit 2 for `effect none`
  as usage, and timed out with exit 1 on a word the firmware does not read;
  the first draft refused the name of a device with two ports (another ZMK
  device on the same Mac) with exit 2, and the rule since, one device's
  first port, is the unit test's, not re-measured; no set was sent, the
  dongle's palette being the morning's; canon t-t63a).
  Hardware claims here and in task bodies carry a date; README carries none
  (it is the consumer's).
- **The hardware record**, the one keyboard this
  module has run on, canon's Cyboard Imprint: builds for both halves
  against ZMK `main` and Cyboard's `zephyr-4.1` (CI, and canon's own tree
  with its patches, 2026-10-19). The USB rule and the boot light on both
  halves (canon #263, 2026-10-19): the boot light on battery, then dark; lit
  on plugging in and dark on unplugging, each half for itself; lit through
  a boot on the cable. The idle rule (`CONFIG_LANTERN_OFF_WHEN_IDLE`): the
  right half on 2026-10-19, canon's logging build with a 20 s
  `CONFIG_ZMK_IDLE_TIMEOUT`: `dark: idle` once the half had sat untouched on
  the cable, `lit: usb powered` at the next key; the five-minute product
  images are canon's (its t-0y3a). The palette, 2026-10-19 with canon's
  logging images on both halves and the Imprint Dongle (slot 0 then went
  through ZMK's underglow): one `dongle.py palette` changed both halves over
  the split (each logged `stored` and `applied`); a half rebooted on the
  cable applied slot 0 from its settings at 0.3 s and took the central's
  resend at 1.8 s; a half flashed fresh, with no palette stored, had it
  1.7 s after boot from the resend; and the central's reboot resent it to
  both halves within 2 s. The bands painted by the module (`src/keys.c`):
  both halves on 2026-10-20 with canon #271's images, five bands from a
  palette the host set while the halves ran on battery, shown when each
  was plugged in (canon t-0967). The countdown (`CONFIG_LANTERN_COUNTDOWN`):
  both halves on 2026-10-20 with canon's trial images (a palette of five
  colours): a new picture every 10.000 s from the last key, the bands after
  every fifth, the bands back at a key, `dark: idle` at ZMK's timeout; a
  cable plugged in after a boot lit the stage the keys' clock said (canon
  t-gsm2, t-x82q). The effects, on both halves with the Imprint Dongle
  relaying (canon's trial images, one effect at a time, 2026-10-21 to
  2026-10-26, then its product images with the pick, 2026-10-26): the thin
  ring, the disc, the stain, the crossing ring in across the split, the
  beams (2026-10-26, canon's product conf plus `CONFIG_LANTERN_BEAMS=y`, the
  pick `beams` sent from the dongle's port), the water (2026-10-27, the same
  way with `CONFIG_LANTERN_WATER=y` and the pick `water`, on both halves)
  and the dart (2026-10-27, the same way with `CONFIG_LANTERN_DART=y` and
  the pick `dart`, on both halves, the bar running in across the split),
  each the user's OK on sight (canon t-6ttk, t-5hqx). The intro's pick
  (2026-10-27, canon's pinned images of 4cafe59 on the dongle and both
  halves, canon t-qvgv): `intro none` at first, then `intro bands` played
  the bands for about a second at a half's cable plugged in and
  `intro star-waves` the ten seconds in red, blue and green, each the
  user's answer on sight. The pick's colour
  (2026-10-27, canon's pinned images of 3b6c21e on the dongle and both
  halves, canon t-rgp5): `effect stain FF0000` dyed red, `effect stain`
  returned the palette's colours, and the stored pick survived the flash
  from the image before the colour. The layer keys and the layer
  (2026-10-28, canon's trial images of 959f194 on the dongle and both
  halves, `CONFIG_LANTERN_LAYER_KEYS=y` on the halves, the pick
  `layer-keys` alone, canon t-6ttk): holding a layer lit its keys in its
  colour, the user's OK on sight; the state went from the relay's queue
  (`src/relay.c`). The wake and the hit from the relay's queue
  (2026-11-02, canon's trial images of zmk-vfx-lantern#34, merged as ef90f08,
  on both halves,
  `CONFIG_ZMK_IDLE_TIMEOUT=20000`, the pick `cross-ring`, the dongle on
  its pinned image, canon t-6ttk): both halves left untouched past the
  timeout, two presses on one half, and the second press's crossing ring
  reached the other half, in both directions, the user's OK on sight (the
  log was not read: the port's ring keeps the boot log only). The symptom
  it answers, the crossing ring not reaching a half left untouched for
  minutes, is the user's report of 2026-10-28; the cause was read from
  the sources, not a log, and held in the host harness's scenes (the wake's
  are in `scripts/harness/policy.c`) and in a session's host model of ZMK's
  activity, event manager and peripheral command handler over the real
  module files (2026-10-28 and 2026-11-01; the model was not kept). The
  heatmap (2026-11-02, canon's trial images of e470587 on the dongle and
  both halves, `CONFIG_LANTERN_HEATMAP=y` on the halves, the pick `heatmap`
  alone, both halves typed, canon t-6ttk): the user's OK on sight, and the
  footprints, which had the user's OK the same morning (the trial images of
  faedf33), dropped for it the same day: the user kept one of the two. The
  tempo (2026-11-02, canon's trial images of 4d95faf on both halves, the
  dongle on its pinned image, the pick `cross-ring`, canon t-6ttk): the
  user's OK on sight; its pick the same day on canon's product images of
  aeec40c on the dongle and both halves: `tempo none` after the flash, then
  `tempo ok off`, `tempo ok on` and the ask `tempo on` (whether a half
  followed `off` was not looked at). README's way to measure `positions`
  (2026-12-24, canon's left half, two trial images, canon t-514n): with
  `CONFIG_LANTERN_PALETTE=n` the conf's six colours showed, and the two images'
  colours gave the six thumb keys the LED numbers of canon's `positions`; the
  other 23 keys were not compared one by one. The pinned images of 03a2daf
  (2026-12-24, on the Imprint Dongle and both halves, canon t-514n):
  `dongle.py check` said `current` for the three, and the user found the keys
  and the light in order.
  - Not on hardware, and README's Status says so too: the key bindings
    `&effect`, `&effect_next`, `&intro` and `&tempo`; the rail in System OFF,
    after a soft off (zmk-vfx-lantern#95, read from ZMK's sources and held in the
    harness's policy step; left out of the session of 2026-12-24); the port on a
    central with ZMK Studio over USB (built only).
  - No such keyboard at hand (canon t-41g7, t-5tyw): the rail-less rule (the
    policy step's builds without the rail, the Corne check build); the slot
    default and the physical layout's places (the harness's ten-key keyboard, the
    Corne check build); the nice!nano's rail as README writes it (built only); a
    keyboard that is not a split, its port, its sends and the crossing ring
    without the hit (the Reviung41 check build, the port step and, for the ring,
    the combos step only).

## Commits, pull requests, fleet files

- glyph: `<:code:>[(scope)]<sigil> <subject>`, English
  ([CONTRIBUTING.md](https://github.com/akira-toriyama/.github/blob/main/CONTRIBUTING.md),
  codes: `glyph emoji`); `glyph lint --range origin/main..HEAD` before pushing,
  `glyph hook install` and `bash ../.github/scripts/picture-ban-check.sh --install-hook`
  (the picture ban's pre-commit hook, from the hub's clone beside this one; it
  fails a commit when that clone has moved, and says how to reinstall) once per
  clone.
- Public repository on free Actions minutes: PR gates are deterministic checks
  only; never add a workflow that calls a paid API. `picture-ban` (the hub's
  reusable, caller `.github/workflows/picture-ban.yml`; canon t-gm39,
  2026-11-08) fails a PR on a tracked picture by name or first bytes, a sprite
  pack, a path naming the sprites' source or a `sprites/` directory, or a
  binary of 16 KiB or more: the ban of the sprite repositories canon and
  zmk-vfx-beacon, carried here too, so no screenshot or picture of the LEDs ever
  enters this public tree (the repository tracks no binary).
- Fleet-managed, never edited here (fleet-sync in akira-toriyama/.github
  overwrites them from its `fleet/`): the files that
  `grep -rl 'managed by fleet-sync' .github docs` lists, and
  `docs/commit-convention.md` and `.github/textlint.yml`, which carry no such
  line. A plain `grep fleet-sync` lists `picture-ban.yml` too, which is this
  repository's own.
- A pull request of more than 10 changed lines stays red at `review-gate` until
  its reviewer adds the `reviewed` label
  ([docs/review-gate.md](https://github.com/akira-toriyama/.github/blob/main/docs/review-gate.md)).
- `glyph.toml` came from `glyph init --gemoji`: edit it, never regenerate it.
