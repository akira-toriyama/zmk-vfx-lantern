# zmk-vfx-lantern

A [ZMK](https://zmk.dev) module for a keyboard's per-key LEDs. It lights them
while USB powers the keyboard and the keyboard is in use, keeps them dark on
battery and after the idle timeout, and plays an intro at boot and whenever a
cable is plugged in. It paints the keys from a palette of six colours the host
hands the keyboard over USB (or the conf's colours until it does), and draws
an effect from every key you press: a ring, a disc, a stain, a ring crossing
both halves, beams, water, a dart, a heatmap, a pinwheel or bars. The effect
draws in the palette's colours or in one colour of the host's choosing, and runs
faster the faster you type when the host says so. Or, while you hold a layer,
the module lights the keys that layer gives a meaning, in its colour.

The host's channel is a USB port of the central, the device that runs the
keymap: a split's central (a half or a dongle), or the keyboard itself when
it is not a split. On a split keyboard each half lights from its own USB
port, the central relays the key presses, the held layer and the host's
choices to the halves, a half gone dark for idle lights again at the other
half's key (where ZMK's sleep is off), and a half that was away catches up
when it is back. A keyboard whose LED supply has an enable pin can hand that
pin to the module, which then cuts the LEDs' power whenever they are dark;
without that, dark LEDs still draw on the battery.

The module paints the strip itself: ZMK's underglow stays off on a keyboard
that carries it. The name: a beacon shows others where you are; a lantern
lights what is at hand. The sibling module
[zmk-vfx-beacon](https://github.com/akira-toriyama/zmk-vfx-beacon) is the beacon.

## Status

The module has run on one keyboard, a Cyboard Imprint: a Bluetooth split with
a dongle and the LED rail. These parts of this page have been built, and some
of them run in tests on a computer, but not tried on a keyboard:

- the least as it stands below: no LED rail, no `slots`, the keys' places from
  the physical layout;
- the LED rail on a nice!nano, and on any board the rail's drop at a soft off;
- the keys that pick: `&effect`, `&effect_next`, `&intro` and `&tempo`;
- the pinwheel and the bars;
- the host's port beside ZMK Studio's;
- a keyboard that is not a split.

ZMK's Corne and Reviung41 are built here, not flashed. If you try the module on
another keyboard, please say in
[an issue](https://github.com/akira-toriyama/zmk-vfx-lantern/issues) whether it
worked.

What it runs on:

- **An nRF52840 board**, the only MCU it has been built for, with ZMK's
  Bluetooth split (`CONFIG_ZMK_SPLIT_BLE`), with or without a dongle, or a
  keyboard that is not a split.
- **`CONFIG_USB_DEVICE_STACK` and `CONFIG_SETTINGS`**, both asserted at build
  time. ZMK turns the settings on with Bluetooth; a board without Bluetooth
  needs `CONFIG_SETTINGS=y` in its conf.
- **Not a wired-only split.** Its central does not build with the palette's
  node or a pick's, and the hit and the layer are left out. A half lights from
  its own USB port alone, so one powered through the cable between the halves
  goes dark after the boot light.

## Using it in a ZMK config

### The least

1. `config/west.yml`: ZMK at `main`, and the module as a project, pinned by
   commit:

   ```yaml
   manifest:
     remotes:
       - name: zmkfirmware
         url-base: https://github.com/zmkfirmware
       - name: akira-toriyama
         url-base: https://github.com/akira-toriyama
     projects:
       - name: zmk
         remote: zmkfirmware
         revision: main
         import: app/west.yml
       - name: zmk-vfx-lantern
         remote: akira-toriyama
         revision: <commit sha>
         path: modules/zmk-vfx-lantern
     self:
       path: config
   ```

   The module needs ZMK `main` (Zephyr 4.1): it is built against `main` only.
   [ZMK's config template](https://github.com/zmkfirmware/unified-zmk-config-template)
   pins the `v0.3` release (Zephyr 3.5), where the module is untried, so a
   config made from the template takes three edits:

   - `config/west.yml`: `revision: main` on the `zmk` project, as above, in
     place of the template's `defaults:`, whose `revision: v0.3` holds for
     every project that names none.
   - `.github/workflows/build.yml`: ZMK's workflow at `main` too (Building it
     with ZMK's CI, below).
   - `build.yaml`: each board by its name on `main`, with its `zmk` variant:
     `nice_nano/nrf52840/zmk` for a nice!nano
     ([ZMK's Zephyr 4.1 post](https://zmk.dev/blog/2025/12/09/zephyr-4-1)).
     `main` has no `nice_nano_v2`. A plain `nice_nano`, as in the template's
     example, stops the build at what only the variant has (for this Corne
     `undefined node label 'led_strip'`; with the LED rail, below, a missing
     `/EXT_POWER`), and ZMK's workflow adds the error `Missing ZMK Compat`.

   The module's `revision` is a commit of this repository's `main` (a release
   tag names one as well; v0.1.0 predates the least on this page).

   ZMK `main` moves under a config, and a change there can break a build that
   passed. Pin the ZMK commit of your last green run then: in the log of its
   build job, the line `HEAD is now at …` under `=== updating zmk (zmk):` has
   its short hash, and `https://github.com/zmkfirmware/zmk/commit/<short hash>`
   shows the full one. The full hash goes in place of `main` on the `zmk`
   project and in the workflow's `@main`.

2. The strip, and the key under each LED. On a split the halves share the node
   and each has its own `positions`, so this takes three files. What both
   halves include, `config/corne.dtsi`:

   ```dts
   / {
       lantern_keys: lantern_keys {
           compatible = "lantern,keys";
           strip = <&led_strip>;
       };
   };
   ```

   The left half, `config/corne_left.overlay`:

   ```dts
   #include "corne.dtsi"

   &led_strip {
       chain-length = <21>;
   };

   &lantern_keys {
       positions = <
            0  1  2  3  4  5
           12 13 14 15 16 17
           24 25 26 27 28 29
                    36 37 38
       >;
   };
   ```

   The right half, `config/corne_right.overlay`:

   ```dts
   #include "corne.dtsi"

   &led_strip {
       chain-length = <21>;
   };

   &lantern_keys {
       positions = <
            6  7  8  9 10 11
           18 19 20 21 22 23
           30 31 32 33 34 35
           39 40 41
       >;
   };
   ```

   These two lists are a stand-in: one LED under each of the half's 21 keys, in
   key order. A real Corne has up to 27 LEDs a half, and the first six of its
   chain sit under no key. With one colour the order does not show, so the
   stand-in is enough for a first light; the bands and the effects need your
   own list ([Measuring `positions`](#measuring-positions)).

   `strip` is the board's LED strip node, the one ZMK's `zmk,underglow` chosen
   names. `chain-length` is the real LED count: the driver sends and buffers
   the whole chain at every frame. `positions` has one entry per LED, in chain
   order (asserted): the key position of the key over it, or of the nearest key
   for an LED under none. Key positions are the keymap's and count across the
   whole split, so the two halves never share a list: a list that both halves
   include builds without a warning and lights the right half as the left. The
   key count is the keymap's (`ZMK_KEYMAP_LEN`: the longest physical layout's
   map where the keyboard has layouts, else the chosen matrix transform's; a
   Corne that chooses its 5-column layout still counts 42).

   A keyboard that is not a split writes all of it in `config/<shield>.overlay`.
   A split has no `config/corne.overlay` beside these files: ZMK reads one
   config overlay a build and tries the shield's shared name before the half's.

   The module takes each key's place from the keyboard's chosen
   `zmk,physical-layout` (the key's centre, in the layout's hundredths of a key
   unit), so a keyboard whose layout has `keys` needs nothing more for the
   effects; one without writes `coords` (below). The places follow the chosen
   layout: a layout selected at run time instead (ZMK Studio) numbers the keys
   differently, and the LEDs and the effects land a key off until the chosen
   one is selected again.

   This repository's check build of ZMK's Corne is this least, the same stand-in
   lists included, plus the split's nodes, every effect, both intros, the tempo
   and two colours: [config/corne.dtsi](config/corne.dtsi),
   [config/corne_left.overlay](config/corne_left.overlay),
   [config/corne_right.overlay](config/corne_right.overlay),
   [config/corne.conf](config/corne.conf). That of ZMK's Reviung41, a keyboard
   that is not a split, is this least plus the palette's and the picks' nodes,
   the port, every effect but the layer keys, both intros, the tempo and two
   colours: [config/reviung41.overlay](config/reviung41.overlay),
   [config/reviung41.conf](config/reviung41.conf).

3. The keyboard's conf, `config/corne.conf`:

   ```
   CONFIG_ZMK_RGB_UNDERGLOW=n
   ```

   The module is the strip's one writer; ZMK's underglow would repaint it at
   every tick (asserted at build time). `&rgb_ug` keys do nothing with the
   underglow off, so take them out of the keymap. The brightness is
   `CONFIG_LANTERN_BRIGHTNESS`, and there is no on/off key. If the underglow was
   last switched off, the LEDs may stay dark after the change: Nothing lights,
   below, says how to clear that. With more than 50 LEDs on one USB port, start
   below the default 16 percent: the current grows with the LED count (The
   brightness, below).

   Everything else is on by default where its node exists:
   `CONFIG_LANTERN_KEYS` from the `lantern,keys` node,
   `CONFIG_LANTERN_ON_USB_POWER` with it (the rule: lit while USB powers the
   keyboard and it is in use, dark otherwise), `CONFIG_LANTERN_OFF_WHEN_IDLE`
   (dark after ZMK's `CONFIG_ZMK_IDLE_TIMEOUT`, your conf's line, 30 s by
   ZMK's default) and `CONFIG_LANTERN_INTRO_BANDS` (the boot light, a second of
   the palette's bands). The colours, the effects and the other pictures are
   conf lines, below.

**On a keyboard with a battery, add the LED rail too** (the first item of
[Then, as you want them](#then-as-you-want-them)) if its board has an
`EXT_POWER` node. Without it dark is a black frame, and black LEDs stay powered:
a half with 29 LEDs drew 10-18 mA at rest with their supply on, and 0.79 mA with
it off. ZMK's underglow switched that supply off along with its LEDs; with the
underglow out of the build, only the rail does. Whatever else the supply feeds,
an OLED for one, goes off with the LEDs.

#### What you should see

With the least alone, every LED is white or every LED is dark:

- **At boot**, on a cable or on the battery: white for a second, the boot light.
- **On a cable**: white until 30 s after the last key, then dark until the next
  key.
- **When a cable is plugged in**: the white second again, and then white if the
  keyboard was in use within those 30 s, else dark until the next key.
- **On battery**: dark, apart from that second at boot.

On a split each half follows its own cable: with one cable, one half lights. The
central half counts the keys of both halves as use; the other half counts its
own alone until it has the hit (The split, below).

#### Nothing lights

Go through these on the half that stays dark:

1. **Is the cable in that half?** A half on battery is dark, whatever the other
   half does.
2. **Press a key on it.** It may be idle.
3. **Did the keyboard use ZMK's underglow or `&ext_power` before?** The LEDs'
   supply may be saved as off. ZMK's `ext_power` driver saves the state of the
   board's `EXT_POWER` and restores it at every boot, and the underglow turns
   that supply off along with its LEDs. An off saved before the change is
   restored under the new firmware too, and the module then writes its frames to
   LEDs without power. One of these clears it:

   - **A key, for once.** Bind `&ext_power EP_ON` in the keymap, with this line
     at its top:

     ```dts
     #include <dt-bindings/zmk/ext_power.h>
     ```

     Press it once and leave the keyboard powered for a minute: ZMK saves the
     state 60 s later (`CONFIG_ZMK_SETTINGS_SAVE_DEBOUNCE`), and a reset or a
     flash before that brings the off back. Then unplug the cable and plug it in
     again, since the module does not repaint a still picture when the supply
     returns. On a split, press it while the other half is connected and it
     reaches both, if the central's board has an `EXT_POWER` node; on a central
     without one, as most dongles, the key does nothing.
   - **The LED rail** (below). ZMK's driver leaves the build, and the saved
     state is not read.
   - **ZMK's `settings_reset` shield**, flashed on every device of the keyboard
     before the firmware
     ([ZMK's steps](https://zmk.dev/docs/troubleshooting/connection-issues#reset-split-keyboard-procedure)).
     It erases the Bluetooth bonds too, the hosts' and the split's.
4. **Check the strip's node.** `strip` names the node of the LEDs under the keys,
   and LEDs past `chain-length` stay dark. With a `lantern,rail` node, its pin and
   polarity are those of the board's `EXT_POWER` node.
5. **Read the log.** Build that half with `snippet: zmk-usb-logging` in
   `build.yaml` ([ZMK's page](https://zmk.dev/docs/development/usb-logging)) and
   open its USB serial port at 115200. Leave the half alone for 30 s, then press
   a key: `dark: idle` and then `lit: usb powered` say that the module does its
   part, and the fault is in the supply (3) or the wiring. `dark: on battery`
   is an old line, from before the cable was in, and
   `frame not written` says that the strip's driver refused the frame.

The module's log lines, all at INFO but the failures (`rrggbb` a colour, `N` a
number):

| Line | Says |
| --- | --- |
| `start: usb powered, boot light on` | the module's start, often before a port is open: USB `powered` or `absent`, the boot light `on` or `none` |
| `boot light: usb powered` | USB power arrived, and the boot light opens |
| `lit: boot light N ms` | the boot light plays, for the picked intro's length |
| `lit: usb powered` | the picture is on the LEDs |
| `dark: on battery`, `dark: idle` | the LEDs went dark, and why |
| `rail on failed: N`, `rail off failed: N`, `rail port not ready`, `rail pin configure failed: N` | the pin of the `lantern,rail` node could not be driven |
| `frame not written: N` | the strip's driver refused the frame |
| `stage N` | the countdown moved to its next picture |
| `other half: in use`, `other half: idle` | the wake: the first relayed press since boot or since the last `idle`, and the idle timeout after the last one; `lit: usb powered` right after `in use` is a half woken |
| `slots 0-1 rrggbb rrggbb stored` (or `unchanged`) | a pair of the palette arrived, on every device |
| `N colour(s) from <port>`, `resent to half N` | the palette, on the central |
| `effect: 0000000N rrggbb stored` (or `unchanged`) | a pick arrived, on every device; `intro:` and `tempo:` have no colour |
| `effect: pick 0000000N rrggbb from <port>`, `effect: resent to half N` | a pick, on the central; the same for `intro:` and `tempo:`, without the colour |

#### Measuring `positions`

If the keyboard has a QMK port with per-key RGB, take the list from there: the
`rgb_matrix.layout` of its `keyboard.json` or `info.json` names the LEDs in chain
order, each with the matrix row and column of its key. Write the ZMK key position
of each.

Otherwise two images show which LED is under which key. The method has run in a
test on a computer and on one keyboard, where the six keys that were compared
came out right. It takes up to 36 LEDs a device, and no more LEDs than the
keymap has keys. Measure each half of a split on its own, with its cable in.

1. Name the LEDs after their numbers: `positions` counts up from 0 in place of
   the key positions, on both halves alike. Give each number a colour with
   `slots`, one entry per key of the keymap. The first image, for 21 LEDs and
   the 42 keys of a Corne:

   ```dts
   &lantern_keys {
       positions = <0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20>;
       slots = <
           0 1 2 3 4 5
           0 1 2 3 4 5
           0 1 2 3 4 5
           0 1 2 3 4 5
           0 1 2 3 4 5
           0 1 2 3 4 5
           0 1 2 3 4 5
       >;
   };
   ```

2. Six colours that are easy to tell apart, a still picture, and no effect, in
   the conf:

   ```
   CONFIG_LANTERN_COLOUR_0=0xFF0000
   CONFIG_LANTERN_COLOUR_1=0x00FF00
   CONFIG_LANTERN_COLOUR_2=0x0000FF
   CONFIG_LANTERN_COLOUR_3=0xFFFF00
   CONFIG_LANTERN_COLOUR_4=0xFF00FF
   CONFIG_LANTERN_COLOUR_5=0xFFFFFF
   CONFIG_LANTERN_COUNTDOWN=n
   CONFIG_LANTERN_PALETTE=n
   ```

   Without the last line, a palette that a host stored wins over the six colours
   ([The palette](#the-palette)).
3. Flash it, and note each key's colour as a number: red 0, green 1, blue 2,
   yellow 3, magenta 4, white 5.
4. The second image has other `slots`, each number's row in place of its column.
   Note the colours again:

   ```dts
       slots = <
           0 0 0 0 0 0
           1 1 1 1 1 1
           2 2 2 2 2 2
           3 3 3 3 3 3
           4 4 4 4 4 4
           5 5 5 5 5 5
           0 0 0 0 0 0
       >;
   ```

5. The LED under a key is number 6 x the second colour + the first. Write the
   keys' positions in the order of those numbers: that list is `positions`. Take
   the `slots` and the lines of step 2 out again. A number that no key showed is
   an LED under none: give it the nearest key's position.

A board or a shield whose devicetree has no LED strip needs that node first:
[ZMK's underglow page](https://zmk.dev/docs/development/hardware-integration/lighting/underglow)
says how to add one.

### Then, as you want them

- **The LED rail.** A keyboard whose LED supply has an enable pin, the
  `control-gpios` of the board's `EXT_POWER` node, hands that pin to the module
  with a `lantern,rail` node, and the module turns the supply off whenever the
  LEDs are dark, so on battery they draw nothing at all. Without the node the
  supply stays the board's, and dark is a black frame, which still draws
  (10-18 mA for 29 LEDs, above).

  The pin often feeds more than the LEDs: on a nice!nano it switches the whole
  VCC output. An OLED, a sensor or a trackball on that supply loses its power
  with the LEDs, on battery and at every idle dark, and a display may stay blank
  after the power is back
  ([ZMK's displays page](https://zmk.dev/docs/features/displays),
  [zmk#674](https://github.com/zmkfirmware/zmk/issues/674)).

  The pin and the time below are the nice!nano v2's; **another board has its
  own**, in the `EXT_POWER` node of its devicetree (the nice!nano v1 has the same
  pin with `GPIO_ACTIVE_LOW`). The hog and the rail take the same pin with the
  same polarity. On a split both halves need these lines, so they go into the
  file that both include, `config/corne.dtsi` in The least; on a keyboard that
  is not a split, into `config/<shield>.overlay`:

  ```dts
  #include <zephyr/dt-bindings/gpio/gpio.h>

  &{/EXT_POWER} {
      status = "disabled";
  };

  &gpio0 {
      lantern_rail_hog {
          gpio-hog;
          gpios = <13 GPIO_ACTIVE_HIGH>;
          output-low;
      };
  };

  / {
      lantern_rail: lantern_rail {
          compatible = "lantern,rail";
          gpios = <&gpio0 13 GPIO_ACTIVE_HIGH>;
          settle-ms = <50>;
      };
  };
  ```

  `settle-ms` is the LEDs' power-up time before the first frame, the `EXT_POWER`
  node's `init-delay-ms` (100 without the line). ZMK's `ext_power` driver has to
  let go of the pin, since it would turn the supply on at init and restore a
  saved state: the node stays disabled, and the gpio hog holds the supply off
  from early boot until the module takes the pin. An `&ext_power` key left in the
  keymap does nothing but log an error, so take it out. `CONFIG_LANTERN_RAIL` is
  on by default where the node exists.

  The nice!nano's rail has been built, not tried on a keyboard. The one that has
  run is the Cyboard assimilator-bt's, `gpio1` 2 with 100 ms:
  [config/imprint.overlay](config/imprint.overlay).

- **The brightness: `CONFIG_LANTERN_BRIGHTNESS`** (default 16, percent of full
  scale) sets the frame's cap and, by default, the picture's brightness, which
  `CONFIG_LANTERN_PICTURE_BRIGHTNESS` (at most it) lowers alone; the effects go
  to full scale under the cap. The current grows with the LED count, at most
  about

  ```
  LEDs x 60 mA x brightness, and with an effect or the star waves + 2 x 60 mA x (1 - brightness)
  ```

  an estimate from 60 mA for a white LED at full scale, not a measurement:
  about 380 mA for 29 LEDs at 16 % with an effect, 580 mA for 50, and 930 mA for
  29 at 50 %. A USB 2.0 port gives 500 mA. Above that the voltage can drop until
  the keyboard restarts, or the port can cut the keyboard off.

- **The bands: `slots`.** One palette slot, 0 to 5, per key position, in
  position order (the whole keymap, both halves of a split), the colour the
  key shows in the bands, the default picture, and the colour of the
  crossing ring and the beams from that key. A table written in the keymap's
  shape reads as the bands. Without it every key is slot 0.

  ```dts
  &lantern_keys {
      slots = < 0 0 0 1 1 1 /* ... one entry per key position */ >;
  };
  ```

- **The places: `coords`**, for a keyboard without a physical layout (or to
  override it): an x and a y per key position, in hundredths of a key unit
  on the whole board (both halves of a split, so a distance reads the same
  from either), at most 30000 each; keymap-drawer's physical layout times
  100 is one source. What measures the board (every effect but the layer
  keys, the gradient, the star waves) asserts one or the other at build
  time.

  ```dts
  &lantern_keys {
      coords = < 0 200 100 200 /* ... an x and a y per key position */ >;
  };
  ```

- **The scatter's shares: `scatter-weights`**, a percentage per palette slot
  (six, at most 100 in all), only with `CONFIG_LANTERN_SCATTER`.

- **The colours: `CONFIG_LANTERN_COLOUR_0` to `_5`** (`0xRRGGBB`, 0 by
  default), the palette the keys paint from until a host hands one, and for
  good on a keyboard without a host, read exactly as a host's palette (The
  palette, below): one line, `CONFIG_LANTERN_COLOUR_0=0x2060FF`, paints
  every key in it (a slot left 0 shows slot 0's colour), six fill the bands
  and the effects' colours (slot 0 left 0 beside a set slot paints white, as
  a host's black slot 0 does); all six 0, every key is white. A stored palette
  wins over them, so a changed line may show nothing: The palette, below, says
  how to clear it.

- **The pictures, the effects and the intros** (what they are: What it does,
  below). The picture is one Kconfig choice, `LANTERN_PICTURE`, the bands
  (`CONFIG_LANTERN_BANDS`) by default: `CONFIG_LANTERN_SOLID=y` paints every key
  in slot 0, `CONFIG_LANTERN_GRADIENT=y` blends the colours across the board by
  the keys' x, `CONFIG_LANTERN_SCATTER=y` throws the slots over the keys at
  random, `CONFIG_LANTERN_NO_PICTURE=y` leaves every key black so that only the
  effects light. `CONFIG_LANTERN_COUNTDOWN` (on by default with the idle rule)
  changes the picture every `CONFIG_LANTERN_COUNTDOWN_STAGE_MS` (10000) from the
  last key until the idle dark; `=n` keeps the picture.

  <a name="the-effects-table"></a>The effects are built one by one, a line of
  the conf each:

  | Effect | Conf line | Port's name | Mask | Needs |
  | --- | --- | --- | --- | --- |
  | The thin ring: a ring in the palette's next colour spreads from the key and fades | `CONFIG_LANTERN_THIN_RING=y` | `thin-ring` | 1 | places |
  | The disc: a disc spreads from the key, the palette's colours passing inside it | `CONFIG_LANTERN_DISC=y` | `disc` | 2 | places |
  | The stain: the thin ring, and the keys near the press keep its colour | `CONFIG_LANTERN_STAIN=y` | `stain` | 4 | places |
  | The crossing ring: a ring in the key's own colour runs across the whole board, both halves of a split | `CONFIG_LANTERN_CROSS_RING=y` | `cross-ring` | 8 | places; on a BLE split, the `hit` node |
  | The beams: light runs outward along the key's row and column | `CONFIG_LANTERN_BEAMS=y` | `beams` | 16 | places |
  | The water: waves spread from the key and add up where they meet | `CONFIG_LANTERN_WATER=y` | `water` | 32 | places |
  | The dart: a bar runs from the key across the rows to the far side of the board | `CONFIG_LANTERN_DART=y` | `dart` | 64 | places |
  | The heatmap: the keys you type most glow, and cool when you stop | `CONFIG_LANTERN_HEATMAP=y` | `heatmap` | 1024 | places |
  | The pinwheel: two arms turn once round the key, in a wheel of the palette's colours | `CONFIG_LANTERN_PINWHEEL=y` | `pinwheel` | 2048 | places |
  | The bars: the key's column stands up from its lowest key and falls, higher the faster you type | `CONFIG_LANTERN_BARS=y` | `bars` | 4096 | places |
  | The layer keys: while you hold a layer, the keys it binds light in its colour | `CONFIG_LANTERN_LAYER_KEYS=y` | `layer-keys` | 256 | a BLE split, the `layer` node |

  The port's name is the host's word for the effect ([The picks](#the-picks)),
  the mask the number a key's `&effect` takes ([Without a
  host](#without-a-host)). Places are the physical layout or `coords`, above.
  The `hit` and `layer` nodes (The split, below) go on each half and on the
  central.

  Which of the built ones draw is the pick's (below), and without a pick the
  choice `LANTERN_EFFECT_DEFAULT` (`CONFIG_LANTERN_EFFECT_DEFAULT_<EFFECT>=y`;
  the stain when built, else the first built) in `CONFIG_LANTERN_EFFECT_COLOUR`
  (`0xRRGGBB`; 0, the default, the effects' own colours from the palette).
  `CONFIG_LANTERN_TEMPO=y` builds the tempo, the effects faster the faster
  you type; whether it runs is the pick's, and without one
  `CONFIG_LANTERN_TEMPO_DEFAULT` (y, it runs).

  The intros: `CONFIG_LANTERN_INTRO_BANDS` (on by default) and
  `CONFIG_LANTERN_INTRO_STAR_WAVES=y`; which plays is the pick's, and
  without one the choice `LANTERN_INTRO_DEFAULT` (the star waves when built,
  else the bands); `CONFIG_LANTERN_INTRO_BANDS=n` with no other intro built
  drops the boot light.

  A missing or conflicting option fails the build with a message naming it; a
  line whose dependencies the keyboard does not meet (the layer keys where no
  BLE split is, the port without a CDC ACM port) is dropped, with a Kconfig
  warning that names them.

- **The palette and the picks.** The host's palette and picks (The host,
  below) and a key's pick (Without a host, below) are ZMK behaviors, a node
  each, in the keymap's behaviors or an overlay (the module's own check
  build includes [config/palette.dtsi](config/palette.dtsi),
  [config/effect.dtsi](config/effect.dtsi), [config/intro.dtsi](config/intro.dtsi)
  and [config/tempo.dtsi](config/tempo.dtsi) from every overlay):

  ```dts
  / {
      behaviors {
          palette: palette {
              compatible = "lantern,behavior-palette";
              #binding-cells = <2>;
          };
          effect: effect {
              compatible = "lantern,behavior-effect";
              #binding-cells = <2>;
          };
          intro: intro {
              compatible = "lantern,behavior-intro";
              #binding-cells = <2>;
          };
          tempo: tempo {
              compatible = "lantern,behavior-tempo";
              #binding-cells = <2>;
          };
      };
  };
  ```

  `CONFIG_LANTERN_PALETTE`, `CONFIG_LANTERN_EFFECT`, `CONFIG_LANTERN_INTRO`
  and `CONFIG_LANTERN_TEMPO_PICK` are on wherever their node exists. A
  keyboard that is not a split needs these four nodes and nothing of the
  split below: the crossing ring then draws the keyboard's own presses
  across it without the hit, and the layer keys, whose layer a split
  central sends, are not built. A split needs two more lines in its central's
  conf, or the build stops: the next item has them.

- **The split.** The palette and the picks travel from the central to the halves
  as ZMK behaviors, carried by the split transport under the node's name, so
  each node exists on every device of the split under the one name (at most 8
  characters, asserted at build time), with two more of a BLE split's (the check
  build includes [config/hit.dtsi](config/hit.dtsi) and
  [config/layer.dtsi](config/layer.dtsi) from every split overlay too):

  ```dts
  / {
      behaviors {
          hit: hit {
              compatible = "lantern,behavior-hit";
              #binding-cells = <2>;
          };
          layer: layer {
              compatible = "lantern,behavior-layer";
              #binding-cells = <2>;
              layers = <1 0  2 1>; /* layer 1 in slot 0's colour, layer 2 in slot 1's */
          };
      };
  };
  ```

  `CONFIG_LANTERN_HIT` and `CONFIG_LANTERN_LAYER` are on wherever their node
  exists on a BLE split; the hit (the central relaying each half's key presses
  to the other half) is what the crossing ring needs, and every other effect but
  the heatmap and the layer keys draws from it, the tempo counts it and the wake
  lights at it; the layer (the central telling the halves which keys the held
  layer binds) is what the layer keys need. Its `layers` pairs each layer to
  show, its index in the keymap, with a palette slot, 0 to 5; the central's node
  needs them (asserted) and only the central reads them, so a half's node may
  leave them out and a change of them is the central's image alone.

  The central's conf needs these lines, and the central's alone:

  ```
  # config/corne_left.conf
  CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING=y
  CONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_QUEUE_SIZE=6
  # for the host's port, on a board without one of its own (The host, below)
  CONFIG_SERIAL=y
  ```

  They do not go in `config/corne.conf`, which ZMK reads for both halves: the
  right half, a peripheral, has neither split option, and Kconfig would warn that
  the lines did not take. The first line is there because a half's battery report
  is what tells the central that the half is back; the palette and the picks are
  resent to it then. The second makes the central's run queue hold a whole
  palette and every pick for every half at once, six invocations a half with all
  three picks: 6 for one peripheral, 12 for a dongle with two halves (ZMK's
  default is 5). Both are asserted at build time.

  ZMK `main` compiles the battery fetching with a write it does not bounds-check
  ([zmk#3522](https://github.com/zmkfirmware/zmk/issues/3522); its fixes,
  [zmk#3556](https://github.com/zmkfirmware/zmk/pull/3556) among them, are
  open). The disconnect of any Bluetooth connection that is not a half's, a
  host's, makes the central write a 0 to index 234 of an array of one byte
  per peripheral (a single byte on a keyboard whose central is a half). On the
  issue's keyboard that write zeroed a variable of the Bluetooth controller
  (late radio events, then a fatal controller assert). A config repository that
  patches ZMK can carry the fix (The one consumer, below, does). ZMK's
  reusable workflow applies no patch, so a central it builds from ZMK `main`
  that hosts connect to over Bluetooth carries the bug until a fix merges.

  A device without a `lantern,keys` node, such as a dongle, keeps and forwards
  the palette and the picks without painting anything. On a split
  peripheral `CONFIG_LANTERN_USB_LATENCY` is on by default with the rule:
  while USB powers the half it asks the central for peripheral latency 0, so
  what the central relays shows at once (The split link, below); `=n` leaves
  the link at the central's latency.

- **The host.** With a USB CDC ACM port on the central, the split's or the
  keyboard itself when it is not a split (`CONFIG_USB_CDC_ACM`),
  `CONFIG_LANTERN_PORT` is on by default, except in a build with ZMK Studio over
  USB (below), and a host sets the palette and the picks by writing a text line
  on that port (The palette and The picks, below; `tools/lantern_port.py` writes
  one: The host, below). Whether the central has a port is its board's: the XIAO
  BLE's devicetree carries one (`board_cdc_acm_uart`), so a central on it, a
  dongle, a half or a keyboard that is not a split, needs nothing more; the
  nice!nano's carries none, so a central on it adds one in its overlay and gives
  `CONFIG_USB_CDC_ACM` the `CONFIG_SERIAL` it depends on (the check build's
  central half of the Corne:
  [config/corne_left.overlay](config/corne_left.overlay),
  [config/corne_left.conf](config/corne_left.conf); its Reviung41:
  [config/reviung41.overlay](config/reviung41.overlay),
  [config/reviung41.conf](config/reviung41.conf)):

  ```dts
  &zephyr_udc0 {
      cdc_acm_uart: cdc_acm_uart {
          compatible = "zephyr,cdc-acm-uart";
      };
  };
  ```

  ```
  CONFIG_SERIAL=y
  ```

  Every okay `zephyr,cdc-acm-uart` node is one more USB serial port on the
  host, and the module reads its lines on all of them but ZMK Studio's: a
  device keeps one UART callback, and Studio over USB (the
  `studio-rpc-usb-uart` snippet's port) needs its own. `CONFIG_LANTERN_PORT` is
  off by default in a build with Studio over USB. Set it to y there when the
  central has another CDC ACM port (the XIAO BLE's board has one); with no
  other port the build fails and says so. The two side by side have not been
  tried on a keyboard.

  Without a host the keyboard has the Kconfig defaults, and a key of the keymap
  can pick (Without a host, below).

### Building it with ZMK's CI

A config repository made from
[ZMK's template](https://github.com/zmkfirmware/unified-zmk-config-template)
builds with ZMK's reusable workflow, the module included, once it has the three
edits of [The least](#the-least)'s step 1. The one in
`.github/workflows/build.yml` calls the workflow at `main`, as the manifest
tracks ZMK `main`:

```yaml
jobs:
  build:
    uses: zmkfirmware/zmk/.github/workflows/build-user-config.yml@main
```

`build.yaml` lists the targets, each board by its name on `main`
(`board: nice_nano/nrf52840/zmk` with `shield: corne_left` and `corne_right`,
say). West fetches the module as a
project of the manifest and Zephyr finds it by its `zephyr/module.yml`;
nothing of ZMK is patched.
[zmk-config-lantern-check](https://github.com/akira-toriyama/zmk-config-lantern-check)
is that repository: the Corne on the nice!nano, the left half the central
with the port, built green by ZMK's workflow
([the run](https://github.com/akira-toriyama/zmk-config-lantern-check/actions/runs/42434412267)).
This repository builds its own check images with a local copy of that
workflow (Building this repository, below).

## What it does

| While | Rail (with one) | LEDs |
| --- | --- | --- |
| USB powers the half: a host, awake or asleep, or a charger | on | lit: the palette's picture |
| the half runs on battery | off | black |
| USB powers the half and its last key is `CONFIG_LANTERN_COUNTDOWN_STAGE_MS` (10 s) or more ago (`CONFIG_LANTERN_COUNTDOWN`) | on | lit: the whole half in the palette's next colour, a new picture every stage, the bands again after the last colour |
| USB powers the half, but ZMK's activity state is idle (`CONFIG_ZMK_IDLE_TIMEOUT` ms, your conf's line, without a key, sensor or pointing input on this half), and no key press of the other half has come for as long (`CONFIG_LANTERN_WAKE_ON_HIT`, on by default with the hit where `CONFIG_ZMK_SLEEP` is off) | off | black, until the next input of either half |
| the boot light: from boot and from each arrival of USB power, for the picked intro's length (the bands a second, the star waves ten) | on | the intro, cable or not |

- Each half decides for itself, from its own USB port and its own activity, and
  the other half's key presses, where the central relays them, keep it in use
  too (`CONFIG_LANTERN_WAKE_ON_HIT`: the LEDs only, ZMK's activity stays idle):
  typing on one half alone keeps the other lit, both go dark within about a
  second of each other the timeout after the last key on either, and a half dark
  for idle lights about `settle-ms` after the other half's press (that press
  itself draws no effect on it, as a half's own waking press does not; the next
  does). The relay reaches a half on USB only, so on battery no press crosses
  the split. The wake is off where `CONFIG_ZMK_SLEEP=y` (ZMK can power the half
  off before the black frame is out, and LEDs that nothing unpowers would keep
  the picture) and with `=n`: typing on one half alone then leaves the other to
  go dark.
- Plugging in turns the rail on (with one) and, `settle-ms` later, plays the
  intro and then writes the picture; unplugging writes a black frame and
  drops the rail 100 ms after. A reset, a suspend (the host asleep) or a
  resume on the cable changes nothing. Idle and the next input switch the
  LEDs the same way; the boot light is never cut short.
- ZMK's soft off (`&soft_off`) and its deep sleep drop the rail at once.
  Without a rail, LEDs whose supply is not ZMK's `ext_power` driver's can keep
  their last picture while the half is off (read from the sources, not tried).
- A cable plugged into an idle half plays the intro and goes dark again until
  its next key or the other half's: USB is no activity to ZMK, and lighting
  on it for longer would leave the LEDs on with no idle event to follow.
- The picture ([src/keys.c](src/keys.c)): each LED shows its key's colour in
  the picture, by default (the bands) the palette slot the `lantern,keys`
  node assigns to the key under it, so the palette's colours fall on the
  keyboard in bands. A slot the host left black shows slot 0, so one colour
  paints every key alike; without a palette the conf's colours stand in
  (`CONFIG_LANTERN_COLOUR_0` to `_5`), and without those every key is white
  (black in the no picture). Each colour is scaled so that its brightest channel is, by
  default, `CONFIG_LANTERN_BRIGHTNESS` percent of full scale (default 16),
  which keeps its hue and saturation; a grey or black scales to white. The
  picture's colours, with the countdown's other pictures and the stain's dye,
  can be dimmed below the brightness (`CONFIG_LANTERN_PICTURE_BRIGHTNESS`, the
  same by default) while the effects keep full scale and the frame's cap stays
  counted from the brightness. A frame goes out only when the LEDs light or
  go dark, when the palette changes while they are lit, when the countdown
  moves a stage, at each throw of the scatter, when the boot light ends, and
  every 30 ms while an effect moves or an intro plays; a still picture ticks
  at no rate.
- The solid (`CONFIG_LANTERN_SOLID`): instead of the bands, every key in slot
  0, the whole half in one colour; the countdown's pictures are then the
  whole half in each distinct colour in turn, slot 0's first.
- The gradient (`CONFIG_LANTERN_GRADIENT`): instead of the bands, the
  palette's colours blended across the whole board by each key's x: the
  leftmost key in the first distinct colour (colours that paint alike count
  once), the rightmost in the last, each key between them the two colours
  around its place mixed in proportion, so no band edges; a blend's brightest
  channel is the picture's brightness, as a colour's. The halves share the
  board: the left half shows the first stretch, the right half the last. A
  colour shows pure only on a key at its place; no key sits between the
  halves, so a colour whose place lies there never does.
- The scatter (`CONFIG_LANTERN_SCATTER`): instead of the bands, the palette's
  slots thrown over the half's keys at random, each slot on as many keys as
  its share of the node's `scatter-weights` (percent per slot, at most 100 in
  all; slot 0 takes what the others leave), thrown again every
  `CONFIG_LANTERN_SCATTER_MS` (default 10000) while the LEDs are lit and at
  every light. Each half throws for itself.
- The no picture (`CONFIG_LANTERN_NO_PICTURE`): every key black while the
  LEDs are lit, so that only the effects light, over black keys (the stain's
  dye stays, as over any picture). The boot light shows the picked intro,
  without a pick the default one (the star waves when built, else the
  bands), so that a half still shows it has power; on the cable the keys
  turn black when it ends. With the countdown on, its first picture
  is the black one and the others the whole half in a colour.
- The countdown (`CONFIG_LANTERN_COUNTDOWN`, on by default with the idle
  rule): from the half's last key, the picture changes every
  `CONFIG_LANTERN_COUNTDOWN_STAGE_MS` (default 10000): the bands, then the
  whole half in each colour of the palette after the first, then the bands
  again, until the idle rule blanks the LEDs (ZMK's idle, or the wake's end),
  on whichever picture the cycle is at then. That makes as many pictures as
  colours: the first colour has no stage of its own (it shows where the bands
  put it), a slot the host left black is slot 0's colour, and colours that
  paint alike at the picture's brightness count once. A key brings the bands
  back and restarts the clock; a cable plugged into a half that typed a while
  ago lights the stage its keys say. The clock is the half's own keys: a
  sensor or pointing input counts for ZMK's idle, not for the stages. The
  colours are the palette's, the host's or the conf's. One colour, or none:
  the bands until the dark.
- The effects: a picture that moves after a key, the ten below, and the layer
  keys, which follow the held layer instead (below the bars). The conf builds
  the ones it wants into the image, and the pick says which of them draw (The
  picks, below): the host's, kept across boots, or without one the effect the
  Kconfig choice `LANTERN_EFFECT_DEFAULT` names, in the pick's colour or the
  effects' own. An effect pulls an LED toward its colour at full brightness and
  never dims the picture; a frame draws at most what every LED white plus two
  keys white at full brightness would (the current: Using it, the brightness),
  so more keys lit at once by an effect on a white picture share that and dim
  alike. With an effect, the picture's brightness
  (`CONFIG_LANTERN_PICTURE_BRIGHTNESS`) must stay below 100 %, except with the
  no picture (asserted). An effect lives its design's time after a press, or on
  a larger board the time its shape needs to cross it (a ring until it has left
  the board, the thin ring its half, the dart until it has run the board's width;
  measured from the keys' places at boot), so a wider board keeps it in sight;
  the beams keep the design's fade, which answers to the gap between the halves,
  the heatmap the 6.7 s its hottest key takes to cool (a life of seven), the
  pinwheel the second its arms take to turn, and the bars the 0.9 s they take to
  rise and fall. A frame keeps moving while a press is within the picked effects'
  life. The presses an effect still draws sit in a ring of sixteen, both halves
  together (the heatmap keeps its heat past it): more presses than that within
  the longest picked life (ten a second on a 29-LED half with the crossing ring,
  fewer on a larger board) drop the oldest press's effect in one frame.
- The thin ring (`CONFIG_LANTERN_THIN_RING`; the pick's `thin-ring`): from
  each key this half presses (and, with the hit below, from the other half's
  keys too, in across the split) a ring one key wide spreads at twelve key
  units a second and fades out over a second, so it has crossed the half when
  it is gone; each press takes the palette's next colour, at full brightness
  within the frame's cap (above), and a key under two rings shows the
  stronger one's colour. Each half counts the presses for itself, so a ring in
  from the other half takes this half's next colour, which need not be the
  colour it has there.
- The disc (`CONFIG_LANTERN_DISC`; the pick's `disc`): from each key this
  half presses (and, with the hit below, from the other half's keys too, the
  disc then living long enough to cross the whole board) a rim spreads at
  twelve key units a second. A key it has passed lights at full brightness
  within the frame's cap (above), which holds a disc harder than a ring, and
  fades back to the picture over half a second, its colour running once
  through the palette's colours in order as it fades: brightest at the rim,
  dark behind it, the palette's colours passing inside. A key under two discs
  shows the stronger one's colour.
- The stain (`CONFIG_LANTERN_STAIN`; the pick's `stain`, the thin ring that
  dyes, and it brings the thin ring): a key within about 4.8 key units of the
  press, where the ring's crest still has 0.6 of its full strength, keeps the
  ring's colour at the picture's brightness from the moment the crest reaches
  it (where two rings have passed, the newer press's colour). So the half is
  painted over in the palette's colours as you type, each press in the next
  colour (a ring in from the other half dyes the keys within its reach too, in
  this half's next colour, as the thin ring's).
  The dye goes when the countdown changes the picture (the next key brings
  the picture back and its ring dyes it afresh), when the pick changes and
  whenever the LEDs light; without the countdown it stays until the LEDs go
  dark.
- The crossing ring (`CONFIG_LANTERN_CROSS_RING`; the pick's `cross-ring`; on a
  BLE split it needs the hit node on this half and on the central, below): the
  thin ring's shape, one key wide at twelve key units a second, from a pressed
  key across the whole board: on a BLE split, a press of this half spreads out
  through the other half, and a press of the other half, relayed by the split
  central, comes in from the gap; elsewhere each press spreads from its key
  across the board, a keyboard that is not a split all of it. It keeps its
  strength until it has left the board, at full brightness within the frame's
  cap (above), and its colour is the pressed key's slot (the node's `slots`), so
  both halves draw one press in one colour. A key under two rings shows the
  stronger one's colour.
- The beams (`CONFIG_LANTERN_BEAMS`; the pick's `beams`): from each pressed
  key four beams run outward at twelve key units a second, two along its row
  and two along its column, each four fifths of a key wide and fading out
  over a second, so the row's have left the half well before they are gone,
  and with the hit a press of the other half sends its row's beam in across
  the split. A key is on the row or the column when its y or x is within half
  a key unit of the pressed key's, so a thumb cluster half a unit off the
  grid makes rows and columns of its own. The colour is the pressed key's
  slot, as the crossing ring's, at full brightness within the frame's cap; a
  key under two beams shows the stronger one's colour.
- The water (`CONFIG_LANTERN_WATER`; the pick's `water`): each pressed key
  starts waves, a front spreading at twelve key units a second with a
  wavelength of three key units behind it, fading out over a second and a
  half and weaker the farther from the key (with the hit the other half's
  presses start waves too, which come in across the split low). The waves of
  every press add up: where two crests meet the surface rises higher, where
  a crest meets a trough it stays still. A key is pulled from the picture
  along the palette's colours by the surface's height, a full crest to the
  first, a full trough to the last, a lower wave to the colours between, and
  as far as the surface is from still, at full brightness within the frame's
  cap: the still surface shows the picture (black with the no picture), the
  pressed key's first waves flicker between the first and last colours four
  times a second, and lower waves, later or farther out, between colours
  nearer the middle.
- The dart (`CONFIG_LANTERN_DART`; the pick's `dart`): from each pressed key
  a bar runs across the rows toward the far side of the board, at sixteen
  key units a second (a key left of the board's middle sends it right, one
  right of it left). The bar is full at its head and gone four fifths of a
  unit from it, full on the pressed key's row and two fifths as strong on the
  other rows, and fades out over 1.2 s. It is in the palette's first colour at
  the key and slides along the colours as it runs, the last colour a board's
  width away, at full brightness within the frame's cap. With the hit the bar
  runs on through the other half, and a press of the other half brings it in
  across the split. A key under two darts shows the stronger one's colour.
- The heatmap (`CONFIG_LANTERN_HEATMAP`; the pick's `heatmap`): each key
  holds a heat, which a press of it raises by an eighth of the scale and a
  press within 2.9 key units of it by up to six hundredths, less the farther,
  and which cools by fifteen hundredths a second; a key shows its heat at
  full brightness within the frame's cap from a third of the scale on
  (four presses of a key within a second), dimmer below, in the
  palette's last colour when cold and running along the colours to the
  first at the top of the scale. So as you type the keys you type most, and
  the keys around them, glow, the hotter the brighter and the nearer the
  first colour, and when you stop the glow cools to the last colour and goes
  out within seven seconds. Each half warms from its own presses only: a
  press of the other half warms nothing here. The effect keeps each key's
  heat itself, so a burst of typing past the engine's ring of sixteen
  presses cools every key to its end; more than sixteen presses of both
  halves within one frame, and the oldest never count.
- The pinwheel (`CONFIG_LANTERN_PINWHEEL`; the pick's `pinwheel`): two opposite
  arms start along each pressed key's row and turn once round the key in a
  second, fading out as they turn (clockwise round a key left of the board's
  middle, the other way round one right of it). An arm is full on its line and
  gone an eighth of a turn from it, and four and a half key units long, fading
  over the last one and a half. Its colour is the way from the pressed key: the
  palette's first colour to the right, the last to the left and the others
  between, above and below alike, at full brightness within the frame's cap. So
  the arms uncover a wheel of the colours, and both halves draw one press in the
  same ones. With the hit, the arms of a key within their length of the other
  half turn over that half's keys too, as a thumb's do. A key under the arms of
  two presses shows the stronger one's colour.
- The bars (`CONFIG_LANTERN_BARS`; the pick's `bars`): each press stands a bar in
  its key's column, from the bottom of the column's lowest key up to 2.7 key
  units in 60 ms, and down to nothing 0.9 s after the press. The bars of a column
  add up, so the columns stand higher the faster you type, like a level meter's.
  A press lifts the columns beside its own too: half as high at one key unit, not
  at all from two on. A key lights as far as the bar covers it, in the colour of
  its height: the palette's first colour on the column's lowest key, the last
  three units up and higher, at full brightness within the frame's cap. So both
  halves draw one press in the same colours. A column is the keys less than half
  a unit apart in x, so thumbs set half a unit off the columns above them have
  their own. With the hit, a key within two units of the other half's columns
  lifts those too, as a thumb does.
- The layer keys (`CONFIG_LANTERN_LAYER_KEYS`; the pick's `layer-keys`; a BLE
  split's alone, since the split central sends the layer: it needs the layer
  node on this half and on the central, below): while you hold a layer that the
  `layer` node's `layers` names, the keys that layer gives a meaning of its own
  light in its colour, the palette slot `layers` gives it, at full brightness
  within the frame's cap (above), and the rest stay as the picture and the other
  effects leave them. A key of its own is one whose binding on that layer is
  neither `&none` nor `&trans` and differs from the default layer's at that key,
  so thumbs a layer repeats from the default layer stay dark. The highest held
  layer that `layers` names shows; a held layer it does not name is passed over
  (keep out a layer a tap raises, such as one behind a hold-tap that holds while
  undecided). A layer shows 60 ms after it comes into view, so a short tap does
  not flash, and goes as soon as no named layer is held. A press draws nothing
  of it; picked with other effects it draws over them and shares the frame's cap
  with them, so its keys dim while a press's effect lives, and a layer of many
  keys or a whitish colour shows dimmer than one of few. A pick's colour paints
  every layer in it, so layers told apart by colour alone then look alike. A
  layer of one half's keys lights that half alone, and only while that half is
  lit: a half gone dark for idle shows it from its own next input, or from the
  other half's press that raises the layer, which wakes it
  (`CONFIG_LANTERN_WAKE_ON_HIT`).
- The pick's colour: with one, every picked effect draws in that one colour
  in place of its own source above (the stain dyes in it too); the picture
  keeps the palette's colours.
- The tempo (`CONFIG_LANTERN_TEMPO`; the pick's `tempo on` and `tempo off`):
  the thin ring, the disc, the stain's ring, the crossing ring, the beams, the
  dart and the pinwheel run faster the faster you type, up to twice their speed
  at eight presses a second over the last two seconds, both halves' presses
  where the hit carries them, and back to their own speed within a couple of
  seconds of the typing slowing. The speed changes smoothly (a time constant of
  about a quarter second), never by a step, and a ring in flight bends its speed
  without jumping. The water, the heatmap, the bars and the layer keys keep
  their own time (at twice their speed the water would blink, and the bars would
  stand about half as high). An effect's life is unchanged, so a ring has left
  the board before its press goes. Whether it runs is the pick of the tempo (The
  picks, below), and without one `CONFIG_LANTERN_TEMPO_DEFAULT` (y: it runs).
  About 270 bytes of RAM.
  rgblight's Velocikey (QMK) and zmk-advanced-underglow-effects-vfx's opacity
  source, from their idea (nothing copied).
- The intros: what the boot light plays, the two below. The conf builds the
  ones it wants into the image (`CONFIG_LANTERN_INTRO_BANDS`, on by default;
  `CONFIG_LANTERN_INTRO_STAR_WAVES`), and the pick says which plays (The
  picks, below): the host's, kept across boots, or without one the intro the
  Kconfig choice `LANTERN_INTRO_DEFAULT` names (the star waves when built,
  else the bands). The boot light opens at boot, cable or not, and again
  whenever USB power arrives, lasts the picked intro's length, and then the
  rule applies; nothing cuts it short, power arriving while it plays does not
  restart it, and keys pressed meanwhile show no effect. A pick that arrives
  while one plays shows at the next boot light.
- The bands (`CONFIG_LANTERN_INTRO_BANDS`; the pick's `bands`): the palette's
  bands for a second, each key its slot's colour at the picture's brightness,
  whatever the picture, so that a half shows it has power.
- The star waves (`CONFIG_LANTERN_INTRO_STAR_WAVES`; the pick's
  `star-waves`): a ten-second show in red, blue and green up to full
  brightness within the frame's cap, not the palette's colours. Each half
  plays it alone, mirrored, from its outermost key to its innermost thumb and
  back. A star crosses the half, red over the outer third of the depths, blue
  over the middle and green over the inner (the thirds the burst ends in),
  and leaves the keys glittering in random primaries. A red, a blue and a
  green wave follow it in; the thumb cluster, its inner keys brightest,
  takes each wave's colour as it arrives, red, then blue, then green, and
  pulses in the three by turns. A red, a blue and a green ring burst back
  out, and the last leaves every key in its third of the half by depth, the
  outer red, the middle blue and the inner green, which hold a moment. The
  three bands then deepen into crests and flow outward at the waves' pace
  for three seconds, each key dark between one colour and the next, and
  stand again, until a star runs back out from the thumbs over them, the
  keys glittering after it as at the start, the last of it out at the end.
  No key mixes two of the colours, and no other colour shows, white
  included.

## The split link

While USB powers a half, the half asks the split central for peripheral
latency 0 on their link; on battery it asks for the link's own latency again,
the central's (ZMK's 30). A half with latency 30 may skip 30 connection
events while it has nothing to send, so whatever the central sends it waits
up to 232.5 ms at ZMK's 7.5 ms interval; at 0 it arrives at the next event.
The LEDs are lit only on USB, where listening at every event costs the
battery nothing, so what the central relays to a lit half shows at once.
`CONFIG_LANTERN_USB_LATENCY` is on by default on a split peripheral whose
LEDs light on USB power ([src/latency.c](src/latency.c)); the interval and
the supervision timeout stay the central's. Zephyr holds a peripheral's
request for the first 5 s of a connection, and the central's host accepts it
(neither ZMK nor this module registers a callback that could refuse it).

All of this is ZMK's Bluetooth split. While a split that has both transports
runs over ZMK's wired one, the hit and the layer reach no half, and a half that
was away gets the palette and the picks only when its battery level next
changes.

The hit (`CONFIG_LANTERN_HIT`, on wherever the `lantern,behavior-hit` node
exists on a BLE split, named `hit` on every device like the palette's node):
the split central sends each key press, a half's or its own, to every other
half as one invocation of the node (param1 the key position,
[src/hit.c](src/hit.c)), from a work queue of the module's own, the relay's
([src/relay.c](src/relay.c)), and only to a half whose
link runs at latency 0, the sign that USB powers it and its LEDs may be lit; a
half on battery is dark and gets nothing. A half notes a relayed press as a
hit for its effects while its LEDs are lit, as one of its own keys, its
countdown's clock ignores it, and dark for idle it lights at it, the wake
(`CONFIG_LANTERN_WAKE_ON_HIT`, on by default; a stock half as the central
needs none, counting the other half's keys through its own listener, as
ZMK's idle does there). The crossing
ring draws it from the other half's key; the beams, the thin ring, the
disc, the water, the dart, the pinwheel and the bars do too, in their own
colours (the beams' row comes in across the split, the water's waves low, the
dart's bar on its way, the pinwheel's arms and the bars' columns from a key near
the split; the heatmap warms nothing from it), the stain dyes with it, and it
counts in the press count the thin ring's colours follow. Delivery is not
confirmed, as the palette's, and the hits share the central's run queue with the palette (the source says what a
half that vanishes while lit costs).

The layer (`CONFIG_LANTERN_LAYER`, on wherever the `lantern,behavior-layer` node
exists on a BLE split, named `layer` on every device like the hit's): the split
central, where the keymap runs, sends every lit half which keys the layer that
shows binds to something of its own and the palette slot of its colour, whenever
that changes ([src/layer.c](src/layer.c)), from the same work queue as the hit
and to the same halves, those whose link runs at latency 0
([src/relay.c](src/relay.c)). A half whose link comes to latency 0, as USB power
arrives, is sent the state of the moment. That change of latency is how the
central learns that USB power reached a half, so with
`CONFIG_ZMK_SPLIT_BLE_PREF_LATENCY=0` on the central (ZMK's default is 30) a
half plugged back in shows a held layer only from the layer's next change. A
half forgets the state when its link to the central goes and when its USB power
goes, and takes none on battery, so a cable plugged back in shows no layer until
the central's state arrives (under the intro the plug-in opens) rather than one
from before. Nothing is kept in the settings: the state is a held key's. A
change is one invocation a lit half for a keymap of up to 61 key positions, two
up to 122, each device counting from its own keymap; the last is marked, so a
half whose keymap counts other chunks than the central's still takes each state
whole.

## The palette

Six colours (`0xRRGGBB`, slots 0..5) that the host hands the keyboard's
central and that the central and every half keep in their settings
(`lantern/palette/colours`); a half's key LEDs show them in the picture
(by default the bands its `lantern,keys` node draws), repainted when a
palette arrives while they are lit and shown at every boot. A set of fewer
than six colours clears the rest to `0x000000`, which the LEDs show as slot
0.

- The host writes a text line on the central's USB CDC ACM port: `palette
  RRGGBB [RRGGBB ...]` (one to six) sets slots 0.. and clears the rest,
  answered with `palette ok` and the six slots as stored; `palette` or
  `palette?` is answered with the six slots, or `palette none` before any; a
  bad line gets `palette error: <reason>` ([src/port.c](src/port.c) is the
  grammar; `tools/lantern_port.py` writes the line and prints the reply, The
  host, below). The central's code invokes the `lantern,behavior-palette` node,
  which ZMK's split transport carries to every half by the node's name, one
  pair of slots per invocation ([src/palette.c](src/palette.c)); nothing is
  bound to a key.
- A half that was away when the host wrote, or that lost its settings, gets the
  palette when it is back: the central resends it a second after each battery
  report of a half, the first of which follows every (re)connection. So the half
  has to report its battery level: ZMK's `CONFIG_ZMK_BATTERY_REPORTING`, which a
  Bluetooth keyboard has unless its conf turns it off. A half writes its flash
  only when a colour changed. A stored palette of another slot count (a device
  flashed across a change of the count) is ignored at load: `palette none` until
  the host sends again.
- Until the host's first palette, and for good on a keyboard without a host,
  the keys paint from the conf's colours (`CONFIG_LANTERN_COLOUR_0` to `_5`,
  Using it: the colours), read as a palette; they are no palette set: the
  port answers `palette none` meanwhile, and nothing is resent or stored.
- A stored palette or pick wins over the conf, across boots and flashes: once
  there is one, a new `CONFIG_LANTERN_COLOUR_0` or `LANTERN_EFFECT_DEFAULT`
  shows nothing. To change a colour or an effect, send the new one from the host
  or press an `&effect` key. To return to the conf's, flash ZMK's
  `settings_reset` shield on every device of the keyboard, then the firmware
  ([ZMK's steps](https://zmk.dev/docs/troubleshooting/connection-issues#reset-split-keyboard-procedure)).
  It erases the Bluetooth bonds too, the hosts' and the split's. A reset of one
  device alone does not do it: the central resends its copy to a half that was
  reset, and the halves keep theirs when the central was.

## The picks

The picks are three values the host chooses (or a key of the central's keymap:
Without a host, below), which the central and every half keep in their settings
and the central resends to a half that is back. One mechanism
([src/pick.c](src/pick.c)) has an instance for each:

- the pick of the effects, which of the effects built into a half's image draw
  and in which colour (`lantern/effect/mask`: the mask, then the colour;
  [src/effect.c](src/effect.c)), so that the effect changes without a flash;
- the pick of the intro, which of the intros built in the boot light plays
  (`lantern/intro/mask`, [src/intro.c](src/intro.c));
- the pick of the tempo, whether the effects run faster the faster you type
  (`lantern/tempo/mask`, on or off; [src/tempo.c](src/tempo.c)).

The image carries every effect and intro the conf builds, and the tempo when it
does. With a pick, and without one, a half does this:

- **Effects.** It draws the picked effects it has, every one of them over the
  last when the pick names several. With no pick stored, or none of its effects
  built, it draws the one the Kconfig choice `LANTERN_EFFECT_DEFAULT` names
  (`CONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING` and so on, one member per built
  effect; without a line the stain when it is built, else the first built
  effect).
- **Intro.** It plays the picked intro when it has it, else the one
  `LANTERN_INTRO_DEFAULT` names (`CONFIG_LANTERN_INTRO_DEFAULT_BANDS`,
  `CONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES`; without a line the star waves when
  built, else the bands).
- **Tempo.** It runs the tempo as picked, and with no pick stored as
  `CONFIG_LANTERN_TEMPO_DEFAULT` says (y).

These defaults are the only picks a keyboard without a host has, unless a key of
its central's keymap picks (Without a host, below).

- The host writes a text line on the central's USB CDC ACM port
  ([src/port.c](src/port.c) is the grammar; `tools/lantern_port.py` writes the
  line and prints the reply, The host, below):
  - `effect <name> [<name> ...] [RRGGBB]` picks these effects on every half and
    the central, answered with `effect ok`, the pick's names in the table's
    order and the colour when set. With a colour every picked effect draws in
    it, the stain dyes in it, and the picture keeps the palette's colours
    (`000000` is none). Without one the effects draw in their own colours from
    the palette.
  - `intro <name>` picks the intro the same way, one name (two get
    `intro error: one intro at a time`), answered with `intro ok` and the name.
  - `tempo on` or `tempo off` picks the tempo (both at once get
    `tempo error: on or off, not both`), answered with `tempo ok` and the state.
  - `effect` or `effect?`, `intro` or `intro?`, `tempo` or `tempo?` are answered
    with the names (and the colour), or `effect none` / `intro none` /
    `tempo none` before any.
- A name not in the word's table gets an error with the names that are
  (`effect error: no such effect (the names: thin-ring disc ...)`, the intro's
  the same way, `tempo error: no such state (on or off)`), a colour without a
  name gets `effect error: a colour alone picks no effect: name one`, and
  neither changes anything.
- `ok` says that the central stored the pick, not that a half draws it: a half
  whose image has none of the picked effects draws its default effect.
- The names, and the bit each carries on the wire: the effects' are in
  [their table](#the-effects-table), each bit as its mask (bits 7 and 9 are no
  effect's; [src/effect.h](src/effect.h)), the intros' `bands`, `star-waves`
  ([src/intro.h](src/intro.h)'s), the tempo's `on` (bit 0) and `off` (bit
  1; [src/tempo.h](src/tempo.h): two bits, since an empty mask is no pick).
  The central's code invokes the `lantern,behavior-effect`,
  `lantern,behavior-intro` or `lantern,behavior-tempo` node, which ZMK's
  split transport carries to every half by the node's name; a key of the
  central's keymap may invoke any of them the same way (Without a host,
  below).
- A stored pick wins over the conf's defaults, across boots and flashes, until
  every device's settings are reset ([The palette](#the-palette)).
- A half that was away when the host wrote gets every pick with the palette,
  a second after each of its battery reports; a half writes its flash only
  when a pick changed. A change of the effects' pick clears the effects' state
  (a ring half-way out, the stain's dye), so the new effect starts clean; a
  change of the intro's shows at the next boot light, of the tempo's at the
  next frame. A device stores the
  host's bits as sent, the ones its image lacks included, so the reply names
  the pick as made (with the names this image knows; `effect none`, `intro
  none` or `tempo none` when it knows none of the stored bits) and an image with more effects
  or intros shows it. The colour is measured in the host harness
  ([scripts/harness/run.sh](scripts/harness/run.sh): every effect in one
  colour); what ran on hardware is in [CLAUDE.md](CLAUDE.md)'s hardware
  record.

### Without a host

A keyboard whose central has no host on its port picks in its conf and its
keymap. The conf: `CONFIG_LANTERN_COLOUR_0` to `_5` are its colours (the palette
a host would hand; Using it: the colours),
`CONFIG_LANTERN_EFFECT_DEFAULT_<EFFECT>=y` names the effect drawn while no pick
is stored (one of the built; without the line the stain when built, else the
first built), `CONFIG_LANTERN_EFFECT_COLOUR=0xRRGGBB` its colour (default 0, the
palette's colours), `CONFIG_LANTERN_INTRO_DEFAULT_<INTRO>=y` the intro,
`CONFIG_LANTERN_TEMPO_DEFAULT` (y) whether the tempo runs. The keymap, on the
central: `&effect <mask> <colour>` on a key picks on press, the mask a sum of
the masks in [the effects' table](#the-effects-table) (several draw together)
and the colour `0xRRGGBB` or 0 for the palette's (`&effect 4 0xFF0000`: the
stain in red); `&effect_next` on a key picks the next effect in the masks' order
(the layer keys before the heatmap), round again after the last, and keeps the
colour (the node `lantern,behavior-effect-next`, in the keymap's behaviors with
`#binding-cells = <0>`, on the central's keymap; `CONFIG_LANTERN_EFFECT_NEXT` is
on wherever it exists on the central, and only there: the send is the
central's). The key steps through the effects the central builds. A dongle builds
none, so there it steps through the whole table, the effects your halves lack
included. With no pick stored its first press picks the effect after
`LANTERN_EFFECT_DEFAULT` (on a dongle the table's first) and keeps
`CONFIG_LANTERN_EFFECT_COLOUR` as read on the central, so a dongle's conf sets
it to the halves' value (it cannot read theirs). Both keys store the pick as the
host's line does, on the central and every half, and a stored pick wins over the
conf's lines from then on ([The palette](#the-palette) says how to clear it);
`&intro 1 0` picks the bands and `&intro 2 0` the star waves for the next boot
light the same way (the node `lantern,behavior-intro`, named `intro`), and
`&tempo 1 0` turns the tempo on and `&tempo 2 0` off (the node
`lantern,behavior-tempo`, named `tempo`). This repository's check build compiles
the bindings: [config/pick_keys.dtsi](config/pick_keys.dtsi).

## The host

The host is whatever writes the lines of The palette and The picks on the
central's port; [tools/lantern_port.py](tools/lantern_port.py) writes one and
prints the reply (standard library Python 3.9 or later, with termios: macOS and
Linux). It is one file: clone this repository, or download it, at the commit
your `config/west.yml` pins, so that it matches the firmware:

```sh
curl -O https://raw.githubusercontent.com/akira-toriyama/zmk-vfx-lantern/<commit sha>/tools/lantern_port.py
```

It does not run on Windows; there, type the same lines in a serial terminal at
115200. In a clone:

```sh
python3 tools/lantern_port.py ports                                # this machine's USB serial ports, each with its product string
python3 tools/lantern_port.py --name Corne palette 2060FF FF2060  # slots 0 and 1, the rest cleared (shown as slot 0): palette ok 2060FF FF2060 000000 000000 000000 000000
python3 tools/lantern_port.py --name Corne palette                # ask: palette 2060FF FF2060 000000 000000 000000 000000, or palette none
python3 tools/lantern_port.py --name Corne effect stain 2060FF    # the stain, in one colour
python3 tools/lantern_port.py --name Corne intro bands
python3 tools/lantern_port.py --name Corne tempo off
```

`--name` is the keyboard's USB product string, `CONFIG_ZMK_KEYBOARD_NAME` (on
a stock split shield the central's; `ports` shows it), looked up among the
machine's USB serial ports through macOS's I/O Registry or Linux's sysfs,
never by a `/dev` name, which follows the USB socket, nor by the USB IDs,
which every ZMK keyboard shares; a device with several CDC ACM ports answers
on every one, so its first is taken, and a name that several devices carry
(two keyboards, told apart by their serial numbers) needs `--port <device>`
instead. The tool passes the word and its arguments through as they are and
knows no name and no colour: the firmware refuses what it does not know and
says why (an argument shaped like a reply, `effect none`, is refused here,
since the firmware would ignore the line: there is no none, a pick names one
or more of the firmware's names). Exit 0 for `ok` or the answer to an ask, 1
for an error reply, no reply (an image without `CONFIG_LANTERN_PORT`, or
another program reading the port, which takes the reply) or no device, 2 for
bad usage. `--wait S` first polls up to S seconds for the device (plugged in,
rebooting, hidden by a KVM switch), tries again within the same S when it goes
away meanwhile, and asks again while the central answers `not ready` (its USB
up before its settings loaded), but not a port that cannot be opened for
another reason (no permission, another program holding it); `--timeout S` (3)
bounds the write and then the reply, after up to three seconds of reading away
what arrived earlier. On Linux the port needs the permission to open it (the
`dialout` group, or a udev rule).

A host of your own writes the same lines and keeps to what the tool does:

- It opens the port raw, 8N1 at 115200, with DTR and RTS raised, and 115200 is
  the only rate it ever sets (1200 baud is zmk-vfx-beacon's bootloader entry on
  a central that builds it, 2400 its screen dump).
- Before the line it writes more spaces than the central's line buffer holds
  (the tool sends 1024) and a newline. Whatever a lost connection left in the
  buffer overflows with them and is dropped at the newline without a reply. A
  bare newline would complete the leftover, run it when it is a command (a set
  typed in a terminal and never sent) and answer it, the answer passing for the
  line's.
- It writes one line at a time and awaits its reply (the central keeps two lines
  waiting and drops a third).
- It reads the reply at the start of a line by its word, since a logging image's
  log lines pass by and one may be finished after it.
- It reads `ok` as stored on the central and queued for the halves. A half that
  is away gets it a second after its next battery report.
- It never writes anything shaped like a reply (`<word> ok ...`, `<word> none`,
  `<word> error: ...`). The central ignores such a line, so an echoing terminal
  cannot start a loop, but a host that answered replies would.
- Only one program reads the port at a time.

The keys can also take the colours of the sprite that
[zmk-vfx-beacon](https://github.com/akira-toriyama/zmk-vfx-beacon)'s Prospector
Dongle plays, once or every morning:
[docs/sprite-colours.md](docs/sprite-colours.md).

## Building this repository

```sh
./scripts/build.sh              # every target of build.yaml, firmware/<shield>.uf2
./scripts/build.sh corne_left   # one
./scripts/build.sh --logging    # with USB logging; the module's lines are INFO
./scripts/build.sh --help       # every option
./scripts/harness/run.sh        # src/ compiled for this machine, its frames and messages checked
```

`build.sh` needs Docker and rsync, on macOS or Linux. It keeps a west workspace
under `~/.cache/zmk-vfx-lantern` and puts the images in `firmware/`. The harness
needs clang, on macOS or Linux, and no Docker; a change under `src/` has to pass
it.

One build runs at a time on a machine: a second one says which run it waits for
and starts when that one ends. The `build.sh` of zmk-vfx-beacon and the
`build-zmk.sh` of the one consumer, below, wait in the same line.

The images are build checks, not a keyboard's firmware:

- Both halves of the Cyboard Imprint: Cyboard's stock config plus the
  consumer-side lines of [config/imprint.overlay](config/imprint.overlay), with
  the rail. The left half is on the module's defaults. The right half is a whole
  consumer's half, every effect and both intros over the no picture, with the
  tempo and the wake ([config/imprint_right.conf](config/imprint_right.conf)).
- The Imprint's `imprint_dongle` shield, the split central with the port.
- Both halves of ZMK's Corne on the nice!nano
  ([config/corne.dtsi](config/corne.dtsi), which each half's overlay includes):
  no rail, no `slots`, no `coords`, the places from the shield's physical
  layout. The left half is the central, with the port its board lacks
  ([config/corne_left.overlay](config/corne_left.overlay)).
- ZMK's Reviung41 on the nice!nano, a keyboard that is not a split, with the
  port on the keyboard ([config/reviung41.overlay](config/reviung41.overlay)).

A consumer's keymap and roles are its own, and no check build's `positions` is a
measurement: each Corne half lists its own keys in key order, the two Imprint
halves share one list. CI builds the same targets where a pull request or a push
to `main` changes a file that the build reads, and weekly against the moving
branches, failing one where a line of its conf does not take (Kconfig only
warns). On a pull request, the summary of each build job says how the image
compares with the base branch's: byte-identical, or the change in FLASH and RAM.
CI runs the harness where a pull request changes `src/`, and the host tool's
tests, `python3 -m unittest discover tools`, on Linux and macOS (a
pseudo-terminal stands for the port). Every push to `main` refreshes one rolling
draft release of the notes, with nothing attached; publishing the draft by hand
creates the tag.

A `--logging` image writes the log lines of Nothing lights, above, to any serial
reader at 115200.

## The one consumer

The one keyboard this module has run on is the Cyboard Imprint of
[akira-toriyama/canon](https://github.com/akira-toriyama/canon), whose config
carries the real overlays and confs; what was seen on its hardware, and when, is
in [CLAUDE.md](CLAUDE.md). Its host is its own `scripts/dongle.py`, whose
`palette`, `effect`, `intro` and `tempo` write the lines of The host to its
Imprint Dongle; its mornings run as [Every
morning](docs/sprite-colours.md#every-morning) says, with that script in the
tool's place. Its keymap binds no pick keys (Without a host), and its patches
carry the fix of zmk#3522 (Then, as you want them: the split).

## License

MIT ([LICENSE](LICENSE)).
