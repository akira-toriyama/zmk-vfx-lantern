# The keys in a sprite's colours

[zmk-vfx-beacon](https://github.com/akira-toriyama/zmk-vfx-beacon)'s Prospector
Dongle plays a sprite, and the key LEDs can take its colours: a tool of
zmk-vfx-beacon prints them, and this module takes them as its
[palette](../README.md#the-palette).

## From a host

In a clone of this repository, with a clone of zmk-vfx-beacon beside it:

```sh
python3 tools/lantern_port.py --name Corne palette $(python3 ../zmk-vfx-beacon/tools/sprite_colours.py sprite.gif)
```

`sprite_colours.py <front.gif> [<back.gif>]` prints the colours the sprite shows
most, one line of five `RRGGBB` words (`--count 6` for six), the one for slot 0
first, from the GIF alone (zmk-vfx-beacon's README, The sprite pack). The line is
the palette's arguments, and `lantern_port.py` is this module's tool
([The host](../README.md#the-host)).

The GIF is the one the device shows:

- For an image built with a sprite (zmk-vfx-beacon's Actions route, or its
  `./scripts/build.sh --sprite`) it is the GIF the image was built from.
  zmk-vfx-beacon's
  `python3 tools/sprite_fetch.py --number <n> --lang en --out <dir>` fetches it
  as `<dir>/sprite.gif` (with the run's inputs as its flags where they were not
  the defaults). The image embeds the front view alone, so that GIF's colours
  are the screen's.
- For a device whose sprite the sprite sender swaps,
  `sprite-sender colours --config <sender.json>` prints the same line for the
  GIF it sent last, its back view counted (zmk-vfx-beacon's README, The sprite
  sender).

The colours are the GIF's: like the GIF, keep them out of anything public.

## Without a host

A keyboard without a host, or one to have the colours from its first boot, takes
them in its conf instead, as `CONFIG_LANTERN_COLOUR_0` to `_5`
([the colours](../README.md#then-as-you-want-them)). This is the one route for a
keyboard whose central has no host on its port. The lines go in the conf of each
device with a `lantern,keys` node: each half's own, or one both halves share, as
the Corne's `corne.conf`, which ZMK merges into every `corne_*` shield's build (a
dongle has no keys for them). In your config repository, if it is private (the
lines are the GIF's colours), with a clone of zmk-vfx-beacon beside it:

```sh
python3 ../zmk-vfx-beacon/tools/sprite_colours.py sprite.gif | awk '{ for (i = 1; i <= NF; i++) printf "CONFIG_LANTERN_COLOUR_%d=0x%s\n", i - 1, $i }' >> config/corne.conf
```

A slot left 0 shows slot 0's colour, so five colours give slot 5 slot 0's; and a
palette from a host wins over them ([The palette](../README.md#the-palette)).

## Every morning

The sprite sender swaps the Prospector Dongle's sprite from a LaunchAgent, which
runs the sender alone (zmk-vfx-beacon's README, The Mac route). For the keys to
follow the day's sprite, the agent runs a script in the sender's place: the swap,
then the colours, so that a morning whose swap failed changes nothing and the
keys keep matching the screen, and then, say, the effect of the day, one of the
built ones in turn by the date. `/Users/you/sprite-morning.sh`:

```sh
#!/bin/sh
set -eu
sender=/Users/you/zmk-vfx-beacon/tools/sprite-sender/SpriteSender.app/Contents/MacOS/sprite-sender
config=/Users/you/sprite-sender/sender.json
port() { python3 /Users/you/zmk-vfx-lantern/tools/lantern_port.py --name Corne --wait 600 "$@"; }

"$sender" daily --config "$config"
colours=$("$sender" colours --config "$config")
# shellcheck disable=SC2086
port palette ${colours:?}
# the effect of the day: the built ones in turn, by the day (UTC)
set -- thin-ring disc stain cross-ring beams water dart heatmap pinwheel bars
shift $(( $(date +%s) / 86400 % $# ))
port effect "$1"
```

The agent's `ProgramArguments`, in place of the sender's:

```xml
  <array>
    <string>/bin/sh</string>
    <string>/Users/you/sprite-morning.sh</string>
  </array>
```

The rest of the plist is zmk-vfx-beacon's: six every morning, the log in
`~/Library/Logs`, which keeps the colours along with the sender's lines (read by
you alone). `--wait 600` waits up to ten minutes for the keyboard (hidden by a KVM
switch, say) and asks again while a rebooted central has not loaded its settings.
A failed swap sends nothing, and the exit status is the first failed step's
(`set -e`; `${colours:?}` stops an empty line, which would ask instead of set).

The effect's names are the port's
([the effects' table](../README.md#the-effects-table)): list the ones your conf
builds. A stored pick of the layer keys is replaced by the day's
(`effect <name> layer-keys` adds them back).
