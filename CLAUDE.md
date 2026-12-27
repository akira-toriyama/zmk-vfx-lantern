# CLAUDE.md

Claude Code のためのメモ: 何が壊れるか、理由がどこにあるか（ソースの header）、build の仕方。
使い方は [README.md](README.md) にある。このファイルを除いて、文書は英語だけで書く。

## この repository は何か

- キーボードのキーごとの LED のための ZMK module。どのソースも、設計とすべての理由を自分の header に
  持つ。device の名前は canon の
  [docs/glossary.md](https://github.com/akira-toriyama/canon/blob/main/docs/glossary.md) に従う:
  Cyboard Imprint（両 half）、Imprint Dongle、Prospector Dongle。
  - 点灯と消灯: USB がキーボード（split では half）に給電し、ZMK の activity state が active の間は
    点灯し、電池で動く間と idle の間は消灯する。boot のときと USB の給電が始まったときは boot light を
    出す（`CONFIG_LANTERN_ON_USB_POWER`、`CONFIG_LANTERN_OFF_WHEN_IDLE`。
    [src/on_usb_power.c](src/on_usb_power.c)）。
  - wake: idle で消灯した split peripheral の half は、もう一方の half の打鍵で再び点灯する。
    その打鍵は central が中継する（`CONFIG_LANTERN_WAKE_ON_HIT`。同じファイル。canon t-6ttk、
    2026-10-28）。
  - rail: consumer が LED の電源の pin を `lantern,rail` node で渡していれば、
    電源も LED と一緒に切り替えるので、電池で動く間に LED は電流を引かない（`CONFIG_LANTERN_RAIL`。
    同じファイル）。
  - picture: module が自分で描く。それぞれの LED は、consumer の node がその下のキーに割り当てた
    palette の slot の色になる。idle の消灯までの countdown では、picture が 10 秒ごとに順に替わる:
    bands、その後に、palette の 2 色目以降が 1 色ずつ。
    - symbol は `CONFIG_LANTERN_KEYS`、`CONFIG_LANTERN_COLOUR_0` から `_5`（host の palette が来るまでの
      色）、`CONFIG_LANTERN_BRIGHTNESS`、`CONFIG_LANTERN_PICTURE_BRIGHTNESS`、
      `CONFIG_LANTERN_COUNTDOWN`、`CONFIG_LANTERN_COUNTDOWN_STAGE_MS`。ソースは
      [src/keys.c](src/keys.c) で、node の表と盤面の寸法は [src/board.c](src/board.c) にある。
    - binding は `lantern,keys`。strip と `positions` は必須。`slots` は任意で、
      無ければどのキーも slot 0 になる。`coords` は、キーボードに `zmk,physical-layout` があれば任意で、
      書かなければその layout のキーの中心がキーの位置になる。
  - bands の代わりになる picture: 1 つの Kconfig の choice（`LANTERN_PICTURE`、
    既定は bands の `CONFIG_LANTERN_BANDS`）で選ぶ。ソースは src/keys.c。canon t-skdt がほかの
    picture を image 1 つずつで試し、no picture を選んだ。
    - solid: どのキーも slot 0（`CONFIG_LANTERN_SOLID`）。
    - gradient: `coords` にあるキーの x に沿って、色を盤面の端から端まで混ぜる
      （`CONFIG_LANTERN_GRADIENT`。`CONFIG_LANTERN_GEOMETRY` を select する）。
    - scatter: slot を node の `scatter-weights` に従ってキーに無作為に撒き、
      10 秒ごとに撒き直す（`CONFIG_LANTERN_SCATTER`、`CONFIG_LANTERN_SCATTER_MS`）。
    - no picture: effect の下で、どのキーも黒い。boot light は変わらず intro になる
      （`CONFIG_LANTERN_NO_PICTURE`）。
  - effect: 打鍵の後に picture を動かす thin ring、disc、stain、crossing ring、beams、water、dart、
    heatmap、pinwheel、bars と、押さえている layer に従う layer keys。
    - symbol は `CONFIG_LANTERN_THIN_RING`、`CONFIG_LANTERN_DISC`、`CONFIG_LANTERN_STAIN`、
      `CONFIG_LANTERN_CROSS_RING`、`CONFIG_LANTERN_BEAMS`、`CONFIG_LANTERN_WATER`、
      `CONFIG_LANTERN_DART`、`CONFIG_LANTERN_HEATMAP`、`CONFIG_LANTERN_PINWHEEL`、
      `CONFIG_LANTERN_BARS`、`CONFIG_LANTERN_LAYER_KEYS`。
      どれも consumer の conf が image に入れるもので、既定は off。
    - src/effects/ の下に effect ごとに 1 ファイルあり、src/keys.c の engine の上で動く。
      描く元になる打鍵は [src/hits.c](src/hits.c) から、表と node の `coords` は src/frame.h と
      `CONFIG_LANTERN_GEOMETRY` を通して受け取る。
  - effect の pick: build した effect のうち、どれを何色で描くか。選ぶのは host（central の port）
    かキー（`&effect <mask> <colour>`）で、boot をまたいで残る。pick が無ければ、
    Kconfig の choice `LANTERN_EFFECT_DEFAULT` と `CONFIG_LANTERN_EFFECT_COLOUR` に従う
    （`CONFIG_LANTERN_EFFECT`。[src/effect.c](src/effect.c)、effect の表は
    [src/effect.h](src/effect.h)、binding は `lantern,behavior-effect`）。
  - キーで次の effect に進める（`CONFIG_LANTERN_EFFECT_NEXT`。[src/effect_next.c](src/effect_next.c)、
    binding は `lantern,behavior-effect-next`、central だけ）。
  - hit: split をまたぐ effect のために、それぞれの half の打鍵を、split central がもう一方の half に
    中継する（`CONFIG_LANTERN_HIT`。[src/hit.c](src/hit.c)、binding は `lantern,behavior-hit`）。
  - layer: keymap の押さえている layer がどのキーを bind し、それを palette のどの slot の色で示すか。
    layer keys のために、split central が両 half に送る（`CONFIG_LANTERN_LAYER`。
    [src/layer.c](src/layer.c)、wire format は [src/layer.h](src/layer.h)、binding は
    `lantern,behavior-layer` で、consumer の `layers` の組を持つ。canon t-6ttk）。
  - relay: hit と layer の両方のための、split central の 1 つの work queue と、
    点灯中の half についての規則（`CONFIG_LANTERN_RELAY`。自動で on になる。
    [src/relay.c](src/relay.c)）。
  - intro: boot light が再生するもの。src/intros/ の下に intro ごとに 1 ファイルあり、
    effect と同じ engine と同じ形の表の上で動く（表は [src/intro.h](src/intro.h)、
    `CONFIG_LANTERN_INTROS`）。
    - bands: palette の band を 1 秒（`CONFIG_LANTERN_INTRO_BANDS`、既定は on）。
    - star waves: 赤・青・緑の 10 秒の show。外側のキーから親指のキーへ行き、
      戻る（`CONFIG_LANTERN_INTRO_STAR_WAVES`、既定は off。canon t-5v1f）。
  - intro の pick: どの intro を再生するか。選ぶのは host（central の port）かキー（`&intro <mask> 0`）
    で、boot をまたいで残る。pick が無ければ、Kconfig の choice `LANTERN_INTRO_DEFAULT` に従う
    （`CONFIG_LANTERN_INTRO`。[src/intro.c](src/intro.c)、binding は `lantern,behavior-intro`。
    canon t-qvgv）。
  - tempo: 打鍵からの時間とともに広がる effect と、回る pinwheel を、直近 2 秒の打鍵が毎秒 8 回に
    なるところで最大の 2 倍まで速める。広がる water と、立って下がる bars は速めない（理由は
    [src/effects/water.c](src/effects/water.c) と [src/effects/bars.c](src/effects/bars.c)）。
    動かすかどうかの pick は、host かキー（`&tempo <mask> 0`）が選ぶ。
    symbol は `CONFIG_LANTERN_TEMPO`、`CONFIG_LANTERN_TEMPO_PICK`、`CONFIG_LANTERN_TEMPO_DEFAULT`
    （数えるのは src/hits.c、pick は [src/tempo.c](src/tempo.c)、binding は `lantern,behavior-tempo`。
    canon t-6ttk）。
  - 3 つの pick に共通の仕組み: 保持、保存、再送（[src/pick.c](src/pick.c)、`CONFIG_LANTERN_PICK`）。
    それぞれの pick のファイルは、[src/pick.h](src/pick.h) の `LANTERN_PICK_DEFINE()` 1 つでできていて、
    この macro が登録を書く。4 つ目の pick も、同じ形の 1 つになる。
  - split link の peripheral latency: USB が split peripheral に給電する間は 0、
    電池で動く間は central の値（`CONFIG_LANTERN_USB_LATENCY`。[src/latency.c](src/latency.c)）。
  - palette: host が central に渡す 6 色。central とすべての half が、それを自分の settings に保存する
    （`CONFIG_LANTERN_PALETTE`。[src/palette.c](src/palette.c)、binding は
    `lantern,behavior-palette`）。
  - host の port: central の USB CDC ACM の port が、palette と pick の行を読む（`CONFIG_LANTERN_PORT`。
    [src/port.c](src/port.c)）。ここでの central は keymap を動かす device で、
    split なら split の central、split でなければキーボードそのもの（canon t-5tyw）。
  - その行を書く host の道具: [tools/lantern_port.py](tools/lantern_port.py)（canon t-t63a、
    2026-11-08）。canon のものでないキーボードのための、sprite の色から palette までの経路になる。
    port の host の側についての文章は、道具の header が持ち、consumer 向けの文章は README の「The host」
    が持つ。
    - stdlib だけの Python 3.9 で書く。3.9 は、macOS の `/usr/bin/python3` が決める下限。
    - device は USB の product string で探し（macOS では ioreg、Linux では sysfs）、
      `/dev` の名前や USB ID では決して探さない。
    - word が取る名前の表は持たない。知らない名前は、firmware が理由を付けて断るからである。
    - rate は 115200 に設定し、ほかの rate にはしない。
    - 行の前に、LINE_LIMIT より多い空白と改行を送る。central の buffer に残っていた書きかけの行を、
      完成させて実行させるのではなく、捨てさせるためである。
    - 2026-11-08 に、Opus が最初の草稿を反証した。先に改行だけを送る形では、
      残っていた set の行が実行され、その返事が host の行への返事として通ることが分かった。
    - 同じ日の、その直しへの 2 回目の反証では、test の device 役の thread が suite を止めうることと、
      prelude の境目を固定する test が無いことが分かり、両方とも直した。
    - 2 回目の反証は、host には塞げない隙を 2 つ残した。どちらもソースで追っただけで、再現はしていない。
      1 つは、USB の reset が CDC ACM の ring に残した完全な行。`cdc_acm_reset_port` は `rx_ready` を
      消すが ring は消さないので、次の host の最初の packet が、prelude より前にその行を流し込む。
      もう 1 つは、`--timeout` より遅い central が、次の run の読み捨ての後に書く返事。
    - `--wait` がやり直すのは、device がいないことが原因のもの（`Failure.retry`）だけ。
      権限で断られた port や、ほかのプログラムがつかんでいる port では、決してやり直さない。
- 1 つの tree に 2 つの役割がある（[config/west.yml](config/west.yml)）。1 つは Zephyr module
  （`zephyr/module.yml` と `dts_root`、`dts/bindings/`、`src/`、`Kconfig`、`CMakeLists.txt`。
  shield も board も無い）。もう 1 つは、CI と [scripts/build.sh](scripts/build.sh) が build する
  zmk-config（`config/`、`build.yaml`）で、次の check build を持つ。
  - Cyboard の stock の Imprint の両 half と `imprint_dongle` shield に、それぞれが要る consumer 側の
    行を足したもの（`config/imprint.conf`、`config/imprint.overlay`、`config/imprint_left.conf`、
    `config/imprint_right.conf`、`config/imprint_dongle.{conf,overlay}`、`config/palette.dtsi`、
    `config/hit.dtsi`、`config/layer.dtsi`、`config/effect.dtsi`、`config/intro.dtsi`、
    `config/tempo.dtsi`、`config/effect_next.dtsi`、`config/pick_keys.dtsi`）。
    - 左 half は module の既定のまま（bands、countdown、bands の intro、effect なし）。
    - 右 half は、canon が half に書く行にする（no picture、countdown は off、intro は両方、
      すべての effect、tempo、ZMK の sleep を off にして wake。canon t-a0c6）。
      canon の half を壊す変更が、まずここで落ちるようにするためである。
  - ZMK 自身の Corne shield を nice!nano に載せたもの（canon t-41g7）。`zmk,physical-layout` と、
    ZMK の underglow が動かすはずのキーごとの strip を持つ、標準の split である。
    - `config/corne.dtsi` は両 half に共通のもの。`config/corne_left.overlay` と
      `config/corne_right.overlay` がそれを include し、自分の half の `chain-length` と `positions` を
      足す。key position は split 全体で通し番号になるからである。conf は `config/corne.conf` と
      `config/corne_left.conf`。
    - consumer が書く最小の構成で build する: `lantern,rail` node も `slots` も `coords` も無く、
      すべての effect、両方の intro、tempo、conf の 2 色がある。Imprint でないキーボードのために、
      rail の無いときの規則、slot の既定、layout から取る位置が compile されるようにする。
    - 左 half は central で、nice!nano の devicetree に無い host の port を持つ
      （`config/corne_left.overlay` が `zephyr,cdc-acm-uart` node を足し、`corne_left.conf` が、
      `USB_CDC_ACM` の依存する `SERIAL` を足す。canon t-c95r、2026-11-08）。
      dongle の無い consumer の形で、`src/port.c` が half の上で compile される。
      XIAO BLE の board は node と `SERIAL` を持つので、dongle の conf にはどちらも書いていない。
  - ZMK 自身の Reviung41 shield を nice!nano に載せたもの（`config/reviung41.overlay`、
    `config/reviung41.conf`。canon t-5tyw、2026-11-09）。split でないキーボードで、
    `zmk,physical-layout` と、ZMK の 11 LED の underglow の strip を持つ。
    - host の port はキーボードそのものにある（nice!nano に無い node は overlay が足す）。palette、
      pick、effect-next のキーの node はあり、hit と layer の node は無い。
    - layer keys を除くすべての effect（layer keys は BLE の split のもので、
      Kconfig の依存がそう決める）と、両方の intro を入れる。split の無いところで、port、送信、
      hit の無い crossing ring が compile されるようにする。
  - half ごとに overlay があるのは、ZMK が 1 つの build でユーザーの overlay を 1 つだけ読み、
    shield の名前より先に shield の directory の名前を試すからである（zmk の
    `app/boards/post_boards_shields.cmake`）。
    - `corne.overlay` は `corne_left.overlay` より先に、`imprint.overlay` は `imprint_left.overlay` より
      先に試される。`imprint_dongle.overlay` は `imprint.overlay` より先になる。
      Cyboard の dongle の shield は、自分の directory を持つからである。
    - 2026-11-08 には、共通の `corne.overlay` が左 half の build に使われ、port が抜けた。
  - Cyboard の stock の役割では、Corne の左 half と同じく、Imprint の左 half が split central になる
    （canon の左 half は peripheral）。check build は、palette と pick の central の側を両方の左 half、
    dongle、Reviung41 で compile し、half の側をすべての half で compile する。
  - どの check build の `lantern,keys` node も、chain をキーの順に取る（`positions`）。これは仮の値で、
    consumer が自分で測ったものに替える。Corne の half はそれぞれ自分のキーを挙げる。
    Imprint の 2 つの half は 1 つの一覧を共有するが、これは build の確認だからできることである。
- ただ 1 つの consumer である [canon](https://github.com/akira-toriyama/canon) は、
  この repository を `config/west.yml` で commit SHA に pin し、本物の overlay と conf を持つ。
  ここでの merge は、canon の pin bump で half に届く。pin bump は、canon のすべての image の
  firmware stamp を動かす（canon の CLAUDE.md）。
- 兄弟の module [zmk-vfx-beacon](https://github.com/akira-toriyama/zmk-vfx-beacon)
  （status advertisement）が、この repository の形の手本である。2 つは意図して分けたままにする
  （canon t-26y4、2026-10-19）。
- 名前は、ZMK の module の規則 `zmk-<type>-<description>`（ZMK の docs の Module Creation）に従い、
  type は `vfx`（"RGB animations"）である。`zephyr/module.yml` の name、repository、
  consumer の west project と path は、すべて `zmk-vfx-lantern` で、古い `zmk-lantern` は決して使わない
  （canon t-g1p7、2026-11-09）。改名するときは 4 つを一緒に動かす。canon の `build-zmk.sh --module` が、
  module.yml の name を west project と照合するからである。
- task は [akira-toriyama/projects](https://github.com/akira-toriyama/projects) の furrow board にある。
  このファイルの `canon t-…` の id は、その task である（`.furrow/bodies/<id>.md`）。
- README は consumer に向けて、consumer が読む順に書く: キーボードで動いたもの（Status）、最小の構成、
  選べるもの、何をするか。canon の task の id、日付、経緯は README に書かず（canon t-41g7）、
  ここに置く。canon の名前を出すのは、License の前の節「The one consumer」（1 台のキーボード、
  その host、その patch）だけで、ほかの場所では "the one consumer" と書く。
  - 同じ規則が、README の「The host」が指す `docs/sprite-colours.md` にも、Kconfig の help と binding の
    description にも当てはまる（canon t-e5pa、2026-11-10）。それらが持っていたものは、「不変条件」
    の節の「consumer 向けの文章がここに残すもの」の項目にある。
  - README が link する `config/` のファイルのコメントは、canon の名前を、1 ファイルに多くても 1 度、
    アドレスを付けて出す。task の id は書かない。
  - 実機の事実とその日付は、「不変条件」の節の最後の項目「実機の記録（hardware record）」に書く。
    README の Status は、まだキーボードで動かしていないものを挙げる。この 2 つは一緒に変える。
- `src/` と `scripts/harness/` のコメントは、今効いている理由を持ち、task の id も経緯も持たない
  （zmk-vfx-lantern#104）。1 つの理由は 1 か所にだけ、それに従って動くファイルの header に置く。

## Build

- `./scripts/build.sh [shield | board:shield]... [--logging] [--kconfig CONFIG_X=V]... [--tag <name>] [--update]`、
  または `--clean` だけ（flag、workspace、検査は script の header にある）。Docker を使い、
  workspace は `$ZMK_WS`（既定は `~/.cache/zmk-vfx-lantern`）、image は
  `firmware/<shield>[-logging][-kconfig][-<tag>].uf2`。最後に要約を出す（sha256 の先頭、FLASH、RAM、
  revision）。
  - 手元の build は、この Mac で同時に 1 本。zmk-vfx-beacon の `build.sh` と canon の `build-zmk.sh` も
    同じ順番に並び、`ZMK_WS` を分けても並ぶ（`~/.cache/zmk-docker-build.lock`）。
    後の run は待っている相手を stderr に出し、空いたら入力を読み直して進むので、
    始める前に `docker ps` を見なくてよい。
  - `--clean` は順番に並ばず、workspace の lock（`$ZMK_WS/.lock`）だけを取る。
    その workspace で build が動いていれば、すぐに exit 1 で止まる。`--clean` が使っている
    workspace での build も、同じく exit 1 で止まる。
  - `--clean` が消すのは `ws/`、`module/`、`kconfig/`、`output/` だけで、同じ既定の directory にある
    harness の出力は残る。4 つのどれかがあるのに `ws/` と `module/` の両方が揃っていない directory は、
    run が exit 2 で断る。
  - `--update` は zmk@main と zmk-keyboards@zephyr-4.1 を進める。`config/west.yml` が、
    最後に正常に終わった update のときのもの（`ws/.west/lantern-updated`）と違うときや、
    その写しが無いときは、run は `--update` が無くても update する。
  - 1 つの run で 1 つの shield を 2 つの board に build すると exit 2 になる。
    image の名前は shield だけで決まるからである。`--tag` を付けて 1 つずつ動かす。
  - `--logging` は log を出す USB の port を足すので、host の port を持つ target は port が 2 つになる。
    中身は ZMK の snippet `zmk-usb-logging` である。`CONFIG_ZMK_USB_LOGGING=y` だけでは、
    board が CDC ACM の node を console に選んでいるところでしか build できず、
    ここではそれは Imprint Dongle だけである（CI、2026-12-23）。
- west の topdir は決して module の root にしない。CI では `$RUNNER_TEMP/ws`、手元では `$ZMK_WS/ws` で、
  repository は `-DZMK_EXTRA_MODULES` で渡す（ZMK の `build-user-config.yml` と同じ）。
  repository の中で `west init` を決してしない。
- `build.yaml` を読むのは [scripts/build-targets.sh](scripts/build-targets.sh) だけで、
  `scripts/build.sh` と CI の matrix がそれを使う。
- build の directory（`$ZMK_WS/ws/build/<image name>/`）ごとに、`build.log`（west の出力。
  最後に FLASH/RAM）、`zephyr/.config`、`zephyr/zephyr.dts`、`zephyr/zmk.map`、`zephyr/zmk.elf` がある。
- **それぞれの target にどの Kconfig の symbol とソースのファイルがあり、どれが無いかは、
  `scripts/expect/<shield>.txt` にある。** [scripts/check-expect.sh](scripts/check-expect.sh) が、
  CI と `scripts/build.sh` で build をそれと比べる。`--logging` か `--kconfig` を付けた image は
  比べない。`Kconfig` か `CMakeLists.txt` を変える pull request は、この 6 つのファイルも変える。
  そこに書いていないこと:
  - `zephyr.dts` では、どの target にも `palette` node（`compatible = "lantern,behavior-palette"`）
    があり、half と Reviung41 には `lantern_keys` node（`"lantern,keys"`）がある。
    Imprint の half には `lantern_rail` node（`"lantern,rail"`）があり、strip は
    `chain-length = < 0x1d >`（29）。Corne の half には rail の node が無く、`< 0x15 >`（21）。
    Corne の左 half と Reviung41 には `cdc-acm-uart` node が 1 つある。
  - Corne の位置は、選ばれている `foostan_corne_6col_layout` のキーの中心である。
    2026-10-27 に SDK の nm と objdump で ELF から読み戻すと、`lantern_coords` は 42 キーを 168 byte に
    持ち、キー 0 は (50, 87)、親指のキー 38 は (598, 358)、`lantern_slots` は 42 個の 0 だった。
  - rail、slot、coords のコード（canon t-41g7）は、Imprint の image を 1 byte も変えなかった。
    split でないキーボードのための gate（canon t-5tyw、2026-11-09）も、ほかの 5 つの target の image と
    `.config` を変えなかった。
  - `CONFIG_ZMK_SLEEP=y` の下では wake は off になる。Cyboard の shield がこれを設定するので、
    Imprint の右 half は、canon の half と同じように sleep を off にする
    （`config/imprint_right.conf`）。
  - 同じ `CONFIG_ZMK_SLEEP=y` から来る `CONFIG_PM_DEVICE=y` は、Imprint の左 half だけにある。
    その zmk.map には `.text.rail_pm_action` がある。
  - port には、keymap を動かす device に CDC ACM の node が要る。dongle の board には 1 つあり、
    Corne の左 half と Reviung41 は overlay のものを持ち、Imprint の左 half には無い。
    そこの port は dongle が受け持つ。
  - effect-next の node はどの target にもあり、その driver は central だけにある。
  - `.config` は hex の symbol の既定値を `0` と書き、autoconf.h は `0x0` と書く
    （`CONFIG_LANTERN_EFFECT_COLOUR`）。
  - `config/pick_keys.dtsi` は、`&effect 1 0xFF0000`、`&effect_next`、`&intro 2 0`、`&tempo 1 0` を、
    どこからも呼ばれない macro の中で bind する。consumer の keymap が書くとおりの形で、
    binding が compile されるようにするためである。
- その行を持たない target で `--kconfig` の行が足すもの（Imprint の左 half は effect を build しない）:
  - effect の行は `CONFIG_LANTERN_EFFECTS=y` と `CONFIG_LANTERN_FRAMES=y` を足し、
    layer keys を除く effect なら `CONFIG_LANTERN_GEOMETRY=y` も足す。別の行がほかの effect を
    指さなければ、`CONFIG_LANTERN_EFFECT_DEFAULT_<the first built effect>=y` も足す。
    effect-next の driver が無いところでは `CONFIG_LANTERN_EFFECT_COLOUR=0` も足す。zmk.map には、
    その effect のファイルと、effect が描く打鍵の `hits.c.obj` が加わる。
  - `CONFIG_LANTERN_STAIN=y` は `CONFIG_LANTERN_THIN_RING=y` を足す。thin ring のファイルは、
    stain のファイルでもある。stain は、build したところでは既定の effect になる。
  - `CONFIG_LANTERN_CROSS_RING=y` は BLE の split で `CONFIG_LANTERN_HIT=y` を assert し、
    `CONFIG_LANTERN_LAYER_KEYS=y` は `CONFIG_LANTERN_LAYER=y` を assert する。
    どちらも select はしない（zmk-vfx-lantern#97。理由は src/effects/cross_ring.c にある）。
    hit の node（`config/hit.dtsi`）と layer の node（`config/layer.dtsi`）がすべての split の
    target にあり、それだけで 2 つを on にする。
  - layer keys は `ZMK_SPLIT_BLE` に依存するので、Reviung41 ではその行が効かず、
    build が失敗する（scripts/check-conf-taken.sh）。
  - `CONFIG_LANTERN_TEMPO=y` は、effect を build していれば `CONFIG_LANTERN_TEMPO_DEFAULT=y` を足し、
    自分のファイルは足さない。拍を数えるのは `hits.c` で、`tempo.c.obj` は pick のものとしてどの
    target にもある。
  - `CONFIG_LANTERN_INTRO_STAR_WAVES=y` は、`CONFIG_LANTERN_FRAMES=y`、`CONFIG_LANTERN_GEOMETRY=y`、
    `star_waves.c.obj` を足し、bands の行の代わりに `CONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=y` を置く。
  - picture の行（`CONFIG_LANTERN_SOLID=y`、`CONFIG_LANTERN_GRADIENT=y`、`CONFIG_LANTERN_SCATTER=y`、
    `CONFIG_LANTERN_NO_PICTURE=y`）は、`CONFIG_LANTERN_BANDS=y` と入れ替わる。
    gradient は `CONFIG_LANTERN_GEOMETRY=y` を、scatter は `CONFIG_LANTERN_SCATTER_MS=10000` を足す。
    choice の `LANTERN_PICTURE` には自分の行が無く、`--kconfig CONFIG_LANTERN_PICTURE=…` は build を
    失敗させる。
- Kconfig を merge する順（後のものが勝つ）: board の defconfig → ZMK の `app/prj.conf` → shield の
  conf → consumer の `config/<prefix>.conf` のファイル → `EXTRA_CONF_FILE` の fragment（build.sh:
  logging、`--kconfig`）→ `-DCONFIG_*`。Cyboard の `boards/shields/imprint/Kconfig.defconfig` は、
  manifest のすべての target で `ZMK_RGB_UNDERGLOW=y` を既定にする。だから consumer の conf は `=n` と
  書かなければならない（half では `src/keys.c` がそれを assert する）。
- ZMK は `main` を、Cyboard の module は `zephyr-4.1` を追う。canon と同じである（理由は canon の
  CLAUDE.md にある）。`build.yml` の毎週の run が、upstream の変更で壊れることを早く知らせる。
- canon とまったく同じ tree（canon の ZMK の pin と patch）に対しては、CI が pull request で canon の
  `imprint_dongle` を build する（下の CI の項目）。canon の half は、canon の
  `./scripts/build-zmk.sh imprint --module <this checkout>` で手で build する（canon #267、
  2026-10-19）。その image には `-lantern` と、canon が pin した入力にその variant を足した stamp が
  付き、`dongle.py check` は `debug` と報告する。
- 道具の test は `python3 -m unittest discover tools`
  （[tools/test_lantern_port.py](tools/test_lantern_port.py)）。
  - port の代わりに pseudo-terminal を置き、`src/port.c` の `feed()` と同じように受け取る thread を
    付ける。LINE_LIMIT とその overflow も同じにする。test は LINE_LIMIT を `src/port.c` の macro と
    pick の表から計算し、読めないものがあれば落ちる。
  - 確かめるのは、残っていた set を prelude が捨てること、logging の image の行の中から返事を
    見つけること、古い出力を読み捨てること、`--wait` の間は `not ready` に聞き直し、
    消えた device を探し直すこと、exit code。
  - fixture として ioreg の plist と sysfs の tree を使い、runner 自身の port の一覧を 1 度だけ取る。
    その machine の port は開かない。
  - pty は、device の側が書く前に test が raw にする。そうしないと、その echo が host の行として
    戻ってくる。device の thread は timeout 付きの select を通して読み、block する read は決してしない。
    macOS では、master の close が、master で block している read を待つからである。落ちた test が、
    そうして 1 度 suite を止めた（上の反証）。
  - `.github/workflows/tools-test.yml` が、`tools/` の下か port のソース（workflow の paths）
    が変わったときに、Ubuntu の runner の python3 と macOS の runner の `/usr/bin/python3`（下限の 3.9）
    で動かす。上限は 10 分。
- host harness は [scripts/harness/run.sh](scripts/harness/run.sh)。module の本物のソースを stub の
  Zephyr と ZMK の上に載せ、macOS か Linux の clang で compile し、それぞれの program が、
  描くものや送るものを確かめる。step の一覧、新しい effect・intro・picture が harness に要るもの、
  出力の場所（checkout ごとに 1 つの directory、同時に 1 run）は、script の header にある。
  - `src/` か `scripts/harness/` の下を変えたら、Docker の check build の前に
    `./scripts/harness/run.sh` を動かす（exit 0 は、すべての step が通ったこと）。
    `src/` の下の `.c` は、どれもどこかの step が compile する。
  - `.github/workflows/harness.yml` は、そのどちらかを変える pull request か main への push で、
    `equiv` を除くすべての step を動かす。required check ではない。その path の外の pull request では
    run が始まらないからである。
  - 1 pixel も動かしてはならない engine、effect、intro の変更では、`run.sh equiv [REF]` も動かす。
    REF の `src/`（既定は `origin/main` との merge base）とこの tree の `src/` を 1 つの program の下に
    置き、picture ごとに 1 度、frame を byte 単位で比べる。
    - REF にファイルの無い effect や intro は、両方の tree から外して名前を出す。だから、
      それを足す pull request は、ほかのものが動かなかったことを示せる。
    - `CONFIG_LANTERN_BRIGHTNESS` は、ここでは picture の 16 より 1 つ上の 17 にする。
      片方の level をもう片方と取り違えれば、違いが出る。
    - rail の規則も、split のソース（`src/layer.c`、`src/hit.c`、`src/relay.c`、`src/latency.c`）
      も compile しない。それらは `policy`、`central`、`link` の step が確かめる。
  - engine の step が使うキーボードは 2 つある。canon の half と、キーの位置を physical layout から取る
    10 キーのもので、後者は `slots` ありとなしで build する。`port` の step には、
    split でないキーボード、キーの LED の無い split central、split の half がある。
  - engine がすべての effect のためにすること（cap、crossing ring と分け合う frame、pick の変更、blank、
    hit の時刻の wrap）は、`harness_engine.c` が effect の表の上で確かめる。
    新しい effect の行がその表に入るまで、`effects` の step は落ちる。
  - flag は書き並べてあるので、Kconfig の gate を見る step は無い。それは check build が見る。
  - port の step のソースに 1 つずつ入れた次の 12 の mutant は、どれもこの step を落とした（2026-12-27）。
    - 送信: split central だけのもののままにする、event の source に守りが無い、組の詰め方が違う、
      intro を 2 つ受け付ける。
    - port: settings の gate が無い。
    - 受け取った側: 描き直さない、effect を消さない、変わっていない palette を保存する。
    - 再送: 1 秒待たずに送る、0 の報告では送らない。
    - effect-next のキー: 色を捨てる、effect を build するキーボードで表全体を回る（2026-11-09 の
      最初の検査には見えず、Opus の review が見つけた）。
  - `src/pick.c` か `src/palette.c` の送信から settings の gate を外した mutant は、この step を落とさない。
    port の gate（`src/port.c` の `ready()`）が先に断るからである（2026-12-27）。
    port を通らない `&effect_next` のキーは、`src/pick.c` の gate だけが断る。それを確かめる step は無い。
- CI は、`build.yml` → この repo の reusable `zmk-build.yml`（ZMK のものを使わない理由はその
  中にある）。job の id `build` と job の名前を変えない。required check の
  `build / Build (<board>, <shield>)` が、それでできているからである。
  - **`config/` の行が 1 つでも効かなければ、build は失敗する。** CI でも
    `scripts/build.sh` でもそうで、後者では `--kconfig` の行も同じ。Kconfig は警告するだけで
    （`was assigned the value`）、Zephyr は build を続ける。8428682 の Reviung41 は、
    そうして `CONFIG_LANTERN_PORT` の無いまま build された（canon t-5tyw、2026-11-09）。
    - [scripts/check-conf-taken.sh](scripts/check-conf-taken.sh) は、kconfig.py が 100 桁で折り返す
      警告を、先に 1 行に戻す。1 行ずつ読むと見落とすからである: `CONFIG_LANTERN_LAYER_KEYS=y` を入れた
      Reviung41 は、2026-12-23 に緑で（run 51250127438）、この script を入れると赤になった
      （run 51255034150）。
    - `config/` のどの行も設定しない symbol についての警告は通す。両方の右 half の board が、
      peripheral の受け付けない `ZMK_USB=y` を設定するからである。
  - main への pull request か push が、build の読むファイルを 1 つも変えなければ、
    それらの job は step を飛ばして動く。`scripts/build-scope.sh` が、そうしたファイルを `unread()` に
    並べ、ほかのものなら build する。項目の測り方はその header にある。規則の表は
    `tests/build-scope.test.sh` で、`build-scope-test.yml` が動かす。build の job の step が新しく
    呼ぶようになった script、workflow、action は、同じ pull request でその一覧から外す。
  - pull request では、それらの job が同じ場所で base branch の image も build し、
    2 つがどう違うかを summary と log に書く: byte 単位で同一か、FLASH と RAM の増減か。
    手で 2 回 build しなくても、コメントや refactoring が image を動かさないことが、これで分かる。
    API は summary を返さないので、`gh run view <run> --log | grep '\*\*'` でその行を出す。
    この step が job を赤くすることはない。
  - job の `Build (akira-toriyama/canon, imprint_dongle)` は、build の読むファイルを変える
    pull request と手動の run で、canon の main を、その pin の代わりにこの checkout を使って
    build する。required check ではない。canon が追随しなければならない変更は、
    canon の main に対になる変更が入るまで赤のままになる。
  - ほかに `shellcheck.yml` と fleet の gate がある。`release.yml` は、notes だけの rolling の
    draft release を保つ（glyph の reusable、verdict-only。この module は image を配らない）。
    手で publish したときに tag が付き、consumer はそれでも commit を pin する。
- ZMK 自身の CI での consumer の形は
  [zmk-config-lantern-check](https://github.com/akira-toriyama/zmk-config-lantern-check) にある
  （canon t-c95r、2026-11-08）。ZMK の `unified-zmk-config-template` の fork で、
  README の manifest（ZMK の `main`、この module は commit で pin）、README の snippet から書いた
  Corne の overlay と conf、`build-user-config.yml@main` に向けた template の `build.yml` を持つ。
  - fork なのは意図したものである。fleet の fleet-sync と repo-settings-sync は、所有者の
    repository のうち、fork でないものすべてに配る。fork でなければ、ふつうのユーザーのものに
    見えるべきこの repository にも、fleet の gate（`@main` の reusable を落とす、zizmor の
    hash-pinning）が置かれる。
  - fork の Actions は有効にするまで off なので、
    `gh api -X PUT repos/<owner>/<repo>/actions/permissions -F enabled=true` で有効にした。
  - その pin は、README の最小の構成が変わったときに手で上げ、ここでの merge のたびには決して上げない
    （その build は、手順どおりに build できることの証明で、gate ではない）。
  - README の zmk#3522 の注意書きは、直しがどれも open だと言う。2026-12-27 の時点でそのとおりで、
    直しは 3 つある: 書き込む側で範囲を確かめる zmk#3556 と、half でない接続の切断を知らせない
    zmk#3589、zmk#3594。どれかが merge されたら、注意書きを消し、「The one consumer」
    にある canon の patch についての句と、canon の patch も一緒に消す（canon の
    `patches/zmk/README.md`）。

## 不変条件

- **`lantern,rail` node を使うなら、LED の rail を ZMK の `ext_power` driver に決して返さない**:
  consumer の EXT_POWER node は `status = "disabled"` のままにする。この driver は init で rail を
  on にし、settings の load で、保存された `ext_power/state/EXT_POWER` を戻す（保存された off が、
  canon の左 half を消灯したままにした。2026-10-19）。そして `CONFIG_ZMK_SLEEP=n` では、
  rail を再び off にするものが無い。module は node の `gpios` を自分で動かし（`CONFIG_LANTERN_RAIL`、
  node があれば既定で on）、そのときまでは hog が POST_KERNEL から pin を low に保つ。
  - この node は device でもあり、`CONFIG_PM_DEVICE` の下では PM action を持つ（`src/on_usb_power.c` の
    `rail_pm_action()`）。ZMK は、soft off でも `CONFIG_ZMK_SLEEP` の sleep でも、
    SoC の電源を切る前にすべての device を suspend し、rail はそこで落ちる。この action が無ければ、
    SoC は rail が on のまま止まりうる。場合分けは header の "The power-off" にある。
  - pin を設定するのは `lantern_init()`（SYS_INIT、APPLICATION）で、device の init ではない。
    Zephyr は APPLICATION での device の init を断る（`Z_DEVICE_CHECK_INIT_LEVEL`）。
  - **node が無いとき、規則は、どこにも無い rail で同じ状態機械を動かす**（`rail_set()` は何もせず、
    settle は 0 ms。canon t-41g7）。電源は board のもので、ZMK の `ext_power` driver が動かすか、
    常に on である。消灯は黒い frame になり、電源を切れない LED では節約が無くなる。
    電源が `ext_power` driver のものなら、driver が保存した off は boot で戻り、
    そうなると module は電源の無い LED に描く。症状と直し方は README の「Nothing lights」にある。
- **half では ZMK の underglow を off のままにする（`CONFIG_ZMK_RGB_UNDERGLOW=n`、
  `src/keys.c` で assert する）。strip に書くのは module だけである。** `rgb_underglow.c` は、
  on の間は 50 ms の tick ごとに、すべての LED を自分の 1 色と effect で描き直す。on と色の状態も、
  boot をまたいで保存して戻す。だから LED ごとの picture は、strip をこれと共有できない。
  2406809 までは、module は LED をこれを通して光らせ、boot のたびに、保存されたその状態を
  上書きしていた。underglow が off なら、frame は何かが変わったときにだけ、ZMK の
  low priority work queue の 1 つの work item から書かれる（`src/keys.c`）。
  `&rgb_ug` のキーは driver が無く、何もしない。
- **最初の評価は settings の commit handler（commit priority 1）から動かし、
  SYS_INIT からは決して動かさない**: `settings_load()`（ZMK の `app/src/main.c`）は、
  すべての init level の後に動き、その set の段で palette を戻す。だから commit の段から始めた
  boot light は、palette の picture を描く。SYS_INIT からでは白を描き、palette 自身の commit が描き
  直さなければならなくなる。frame は組み立てるときに palette の atomic を読むので、
  2 つの commit handler の順は問わない。
- **rail の状態は、すべて system work queue の上にある**（USB と activity の event、各段、最初の評価）。
  新しい入口は、そこに work を submit し、状態には決して触らない。
  - **picture は、ZMK の low priority work queue で組み立てて書く**（`src/keys.c`: work item は 1 つ、
    望む状態は atomic、2 回の submit は 1 回にまとまる）。`led_strip_update_rgb()` は SPI の転送の間
    block するので、ZMK がキーの event を処理する system work queue にも、half が palette の behavior を
    動かす Bluetooth の receive queue にも置かない。
  - 呼ぶ側が伝えるのは、点灯、消灯、変わったこと、そして boot light の始まりと終わりで、
    pixel には決して触らない。`lantern_keys_boot_light()` は intro が build するもので
    （`CONFIG_LANTERN_INTROS`）、on と言われると、pick を決め、intro を始め、その長さを返す。
  - boot light は、boot のときと USB の給電が始まったときに始まり（`src/on_usb_power.c` の listener。
    rail のほかの状態と同じ system work queue の上）、選ばれた intro の長さだけ続く。
    動く intro の script は、その長さに収まることを assert する（`src/intros/star_waves.c`）。
  - **countdown の時計と tick も、system work queue の上にある**（`src/keys.c`:
    その half の最後のキーの時刻と、stage を計算して次の境目に自分を仕掛ける delayable な work item。
    stage は 1 つの atomic として描く側に渡る）。だから light、blank、boot light は
    system work queue から呼び、refresh はどの thread から呼んでもよい。
- **idle の timeout は consumer が設定する ZMK の `CONFIG_ZMK_IDLE_TIMEOUT` で、
  消灯は ZMK の idle の状態か、wake の終わり（下）である**: ZMK はすでに、half のキー、sensor、
  pointing の入力を数えている。
  - countdown（`CONFIG_LANTERN_COUNTDOWN`）は、自分の時計で `CONFIG_LANTERN_COUNTDOWN_STAGE_MS`（10 s）
    ごとに picture を変える。ZMK が最後の入力の時刻を外に出さないからである。この時計は、
    消灯中も含めて、その half 自身のキーを数える。split central にはもう一方の half の position の
    event も届くが、数えない。
  - 点灯しても、この時計は最初に戻らない。しばらく前に打った half にケーブルを挿すと、
    そのキーの時刻が示す stage で点灯する（Opus の review、2026-10-20）。ただし idle の timeout を
    過ぎていれば、最初に戻る。この時計が数えないものが half を点灯させたしるしだからである。
    それは sensor か pointing の入力（canon t-gsm2: Imprint の trackball は使っていない）か、
    もう一方の half のキーで、後者は split central では ZMK の activity を、
    peripheral では wake を通して届く。
  - 750f413 までは、stage は timeout を色の数で割ったもので、最後の色が消灯まで続いた。
    10 秒ごとの繰り返しは、ユーザーが実機で見て選んだ（t-x82q）。
  - idle の half にケーブルを挿すと、boot light の intro を再生し、その終わりに消灯する。
    時間で終わる点灯なので、idle の event は要らない。次に自分のキーか、もう一方の half のキー（wake）
    が押されるまで、ほかには何も点灯しない。これは意図した動作である（理由はソースにある）。
- **この規則の入力のうち、module 自身のものは wake だけである**（`CONFIG_LANTERN_WAKE_ON_HIT`、
  canon t-6ttk、2026-10-28。2026-10-20 の調査は先送りにしていたが、ユーザーが選んだ）。
  - 理由: central が hit として中継するもう一方の half の打鍵は、peripheral の ZMK には入力にならない。
    command の handler は event を上げず、偽の position か sensor の event を作れば、
    キーとして central に送られてしまう。だから idle で消灯した half は、もう一方の half のキーでは
    決して点灯せず、split をまたぐ effect は、idle の timeout（canon では 5 分）
    の後はそこで止まっていた。
  - 規則は、最後に中継された打鍵から idle の timeout の間、half を使用中とみなす。
    時計は自分のものを使う（`src/on_usb_power.c`）: hit の handler が Bluetooth の receive queue から
    書く 1 つの atomic と、動くたびにそれを読み直す、system work queue の 1 つの delayable な
    item である。だから、reschedule で打鍵を取りこぼすことは無い。その間も ZMK の activity は
    IDLE のままで、電池の sampling も止まっている。
  - half を起こした打鍵そのものは、自分のものでも中継されたものでも、effect を描かない。
    `src/keys.c` は消灯中の打鍵を捨て、点灯はその後に、rail があるところでは settle の後に
    来るからである。次の打鍵からは描く。
  - `CONFIG_ZMK_SLEEP` の下では off になる（Kconfig）。そこでは、ZMK は SLEEP を上げる work item の中で
    SoC の電源を切る。黒い frame が出る前になることもあり、`lantern,rail` node も ZMK の
    `ext_power` driver も電源を切り替えない LED は、System OFF の間も picture を残すことになる。
  - Cyboard の stock の Imprint の half は sleep が on である。Imprint の右の check build は、
    canon が自分の half でするのと同じように、それを off にする（`config/imprint_right.conf`）。
    だからその half は、Corne の右 half と同じく wake を build する。
- `lantern,keys` node の無い target は、描く部分をまったく build せず（`CONFIG_LANTERN_KEYS` は
  `DT_HAS_LANTERN_KEYS_ENABLED` に依存する）、規則もまったく build しない
  （`CONFIG_LANTERN_ON_USB_POWER` は `LANTERN_KEYS` に依存する。picture が無ければ、
  規則には見せるものが無い）。rail は、その node があるときだけ build する（`CONFIG_LANTERN_RAIL` は
  `DT_HAS_LANTERN_RAIL_ENABLED` に依存する）。`lantern,behavior-palette` node の無い target（canon の
  Prospector Dongle）は、palette をまったく build しない。どれも、node は target ごとに多くても
  1 つである（BUILD_ASSERT）。
- **`positions` と `chain-length` は consumer が測ったもの、`slots` は consumer の band、
  `coords` は consumer の配置で、キーの数は ZMK のものである**: `src/frame.h` の `KEY_COUNT` は
  `ZMK_KEYMAP_LEN` で、決して表の長さではない。これは、キーボードに layout があれば最も長い
  physical layout の map の長さ、無ければ選ばれた matrix transform の長さになる。
  だから 5 列の layout を選ぶ Corne の consumer も、42 個の slot を書く。
  - `src/board.c` は、長さ（`slots` は、あれば keymap と同じ数。`coords` は、あればその 2 倍）
    と範囲（position はキーの数より小さい、slot は `LANTERN_PALETTE_SLOTS` より小さい、
    座標は 2 乗した距離が 32 bit に収まるように 30000 以下）を assert する。`src/keys.c` は、
    `positions` の項目の数が strip の `chain-length` と同じことを assert する。
  - 順や位置を assert するものは無い。順を間違えると、正しい色が違うキーに出る。表を間違えると、
    matrix の上では丸く、盤面では丸くない ring になる。どちらも、分かるのは実機だけである。
  - canon t-69g7 は、Cyboard 自身の chain の順（その QMK firmware の LED の map）を取り、
    両 half で band が正しいのを見た。band の中の順は測っていない。coords は imprint.json の
    100 倍である。
  - `slots` が無ければ、どのキーも slot 0 になる（bands、crossing ring、beams では 1 色）。
  - 盤面を測るものがあるとき（`CONFIG_LANTERN_GEOMETRY`）に `coords` が無ければ、
    キーボードが選んだ `zmk,physical-layout`（選んでいなければ最初のもの）がキーの位置を決める。
    それぞれのキーは、layout でのそのキーの中心に、layout の単位（キー 1 unit の 100 分の 1）で置き、
    回転したキーは回転していないものとして扱う。
  - この位置は、build のときに devicetree から決まる（layout の `keys` への `LISTIFY`）。
    ZMK の実行時の選択には決して従わないので、ZMK Studio が layout を切り替えても、
    選んだ layout の位置のままになる（canon t-41g7）。
  - 盤面の寸法は layout のキーから測る（`BOARD_KEYS`）。`ZMK_KEYMAP_LEN` のほうが長いことがある（同じ
    キーボードの、もっと長い layout）。`positions` は、その layout のキーを挙げなければならない
    （assert する）。
  - 盤面を測るものがあるのに `coords` も layout も無いキーボードは、build が失敗する。
  - driver は、frame のたびに `chain-length` 全体を buffer に持って送る（Cyboard の overlay は、
    仮の値の 150 と書いている）。だから consumer は本当の数を設定する。
- **palette の node の名前は、split のどの device でも `palette` で、呼び出しの 2 つの parameter は
  wire format である**: ZMK の split transport は、behavior を node の名前と param1/param2 で運ぶ。
  名前は最大で 8 文字である（Bluetooth の payload の `ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN` は終端を含めて
  9）。`src/node_name.h` がそれを build のときに assert し、half に送る新しい behavior は、
  そこの `LANTERN_ASSERT_NODE_NAME(DT_DRV_INST(0))` を 1 度呼ぶ。
  - だから central と half は、名前と詰め方で一致しなければならない（`src/palette.c`:
    param1 = 組 << 24 | 1 つ目の slot の 0xRRGGBB、param2 = 2 つ目の slot のもの）。
    どちらかを変えるなら、すべての device で一度に変わる（canon は、pin bump で 4 つの target をすべて
    flash する）。
  - **hit の node の名前は、どの device でも `hit` で、その呼び出しも wire format である**（`src/hit.c`:
    param1 = key position、param2 = 0、press だけ）。
    - central は、relay の work queue（`src/relay.c`）から `zmk_split_central_invoke_behavior()` で
      送り、system work queue からは決して送らない。ZMK の run queue が一杯だと、
      そこへの put は 100 ms 以上待つことがあり、system work queue は host への Bluetooth の TX と
      half のキーの event を運ぶからである。
    - 送る相手は、link の peripheral latency が 0 の half だけである。0 は USB で
      給電されているしるしになる（`src/latency.c`）。電池で動く half には何も届かない。
  - **layer の node の名前は、どの device でも `layer` で、その呼び出しも
    wire format である**（`src/layer.h`）。
    - 1 つの状態を、61 の key position ずつの chunk に分けて送る。chunk の番号は event の position の
      下位 7 bit に入れ、最後の chunk には最上位の bit で印を付ける（wire の上では 1 byte）。
      param1 は chunk の最初の 32 position、param2 の下位 29 bit は残りの position、
      上位 3 bit は palette の slot。layer が無ければ 0 にする。press だけを使う。
    - 1 つの状態の chunk は順に届き、half は、印の付いた chunk で全体をまとめて受け取り、
      自分の keymap が持つ chunk だけを残す。だから device ごとの keymap で chunk の数が違ってもよい。
      例えば 58 キーの central の 1 つと、76 キーの half の 2 つである。数の違う組を確かめるのは
      host harness だけになる（module の check build は、stock の dongle が 82、
      その half が 76 の key position で、どちらも chunk は 2 つ）。
    - central は、keymap（表示している layer の binding のうち、`&none` でも `&trans` でも既定の
      layer のものでもないもの）と、node の `layers` の組から状態を計算する。
      組を読むのは central だけである（central では assert し、half では任意）。
    - central は、relay の queue から latency 0 の half に送る。送るのは、状態が変わったとき、
      boot の 1 秒後に 1 度、half の link が latency 0 になったとき（central での Zephyr の
      `le_param_updated`）である。現れる layer は 60 ms の settle の後に送り、
      何もこの settle を縮めない。
    - この送り方は、Opus の review（2026-10-28、3 回）を経ている。1 回の run は layer を 1 度だけ読み、
      listener がその layer をすでに聞いていて、待っている settle も、読んだ後に queue に入った run も
      無いときにだけ送る。だから、読む前後に仕掛けられた settle も、前後の release も、
      settle の外で layer を送らせない。
    - これは、`zmk_layer_state_changed` の subscriber の順によらない。subscriber には、
      block しうる canon の vkey の listener もある。half が latency 0 になったときの再送は、
      待っている settle が終わるのを待つ。
    - half は、link か USB の給電が無くなると状態を捨て、電池で動く間は受け取らない（USB は ZMK の
      event で知る。その間に届いたものを half が捨てるのも、同じ event に従う）。
    - half では、behavior は Bluetooth の receive work queue で動き、link の終わりと USB の event は
      system work queue で動く（Zephyr の conn.c は、切断をそこの deferred work から知らせる）。
      どれも cooperative なので、store への書き込みどうしが割り込み合うことは決して無い。
      layer のものは、settings にも、電池の報告での再送にも入らない。
  - **pick の node の名前は、どの device でも `effect`、`intro`、`tempo` で、
    その呼び出しも wire format である**（3 つとも `src/pick.c`: param1 = pick、つまり `src/effect.h`、
    `src/intro.h`、`src/tempo.h` の bit の mask。param2 = effect では色、intro と tempo では 0。
    release は、キーのものも含めて何もしない）。
    - **`LANTERN_EFFECT_LIST`、`LANTERN_INTRO_LIST`、`LANTERN_TEMPO_LIST` の bit と名前も
      wire format である**（settings の値、port の word、canon の `dongle.py effect`、`intro`、
      `tempo`）。行の番号も名前も、決して変えない。新しい intro は、末尾に足す 1 行になる。新しい effect は、
      次に空いている bit（7 と 9 は決して使わない。下を見る）を取る 1 行で、layer keys の上に入る。
      layer keys は表の最後の行のままにする（`src/effect.h`）。
    - effect の param2 は色で（`0xRRGGBB`、0 は palette の色）、`lantern/effect/mask` の下に mask の
      後ろに続けて 1 つの値として保存する。だから、電源が落ちても、mask に別の pick の色が付いて
      残ることは決して無い。色ができる前の image が保存した mask だけの値は、色 0 として読む。
      intro と tempo の param2 は 0 である。
    - central の keymap のキーは、`&effect <mask> <colour>`、`&intro <mask> 0`、
      `&tempo <mask> 0` を bind できる。ZMK は keymap を central で動かし、GLOBAL の behavior は、
      central で動かす前にすべての half に運ぶ（`app/src/behavior.c`）。
    - `&effect_next` も bind できる（`src/effect_next.c`、`BEHAVIOR_LOCALITY_CENTRAL`）。
      これは split を越えて運ばれることが無いので、node の名前は 8 文字に縛られない。
      この central が build する effect（1 つも build しなければ表全体）の中で、
      保存された pick の次の bit を計算し、`lantern_effect_send()` で送る。
    - canon の keymap はどれも bind しておらず、どれも実機で確かめていない（check build の
      `config/pick_keys.dtsi` が、4 つの binding を compile する）。
  - hit と layer の状態は、run queue を palette と共有する。点灯中の half が消えても、
    supervision timeout の間は link が残り、その間に中継したものが queue を埋めることがある
    （`src/hit.c` の header）。
  - link の slot は、ZMK の `peripheral_slot_index_for_conn()` から取る。ZMK に header が無いので、
    `src/relay.c` で宣言している。ZMK がこれを改名するか static にすれば、build の linker が
    失敗して分かる。signature だけが変わったときは、何も知らせずに通る（C の linker は名前だけを
    照合する）。
  - `LANTERN_EFFECT_LIST` の bit 7 と 9 は、どの effect のものでもなく、これからも決してどの
    行のものにもしない。7 は、main に届かなかった canon t-6ttk の試用の effect が使い（2026-10-27）、
    9 は、main に届いた日に heatmap に替えてやめた footprints が使った（2026-11-02）。
    どちらかを動かした device は、その bit を settings に持っていることがある。
  - half は、中継された打鍵を Bluetooth の receive queue から記録する（`lantern_keys_hit()`）。
    `src/hits.c` の ring は compare-and-set で進むので、ZMK の cooperative な thread ならどれが
    記録してもよい（`keys.h` は、hit を呼び出し元の 1 つに挙げている）。その打鍵で countdown の時計を
    動かすことは決して無い。
  - hit を build すると、beams、thin ring、disc、water、dart、pinwheel、bars は、もう一方の half の
    打鍵も描く。disc の寿命は、half ではなく盤面全体に届く長さになる（`disc_life()`）。
- **palette の変更は、central でも、すべて behavior を通る**: port は parse と返事だけをし
  （`lantern_palette_send()`。渡されなかった slot は消す）、central は、half が動かすのと同じ handler で
  自分の写しを保存する。handler は、組が変わったときに、点灯中だけキーの LED を描き直す。boot では、
  最初の frame が palette を自分で読む。0 以外の slot が黒なら slot 0 の色を描き、
  slot 0 が灰色か黒なら白を描く。
- **central の run queue は、すべての half への palette 全体とすべての pick を、
  一度に持てる**（`CONFIG_ZMK_SPLIT_BLE_CENTRAL_SPLIT_RUN_QUEUE_SIZE` は、3 つの pick があれば
  half ごとに少なくとも 6 回の呼び出し、2 つの half で 12。`src/pick.c` で assert する。
  `src/palette.c` は palette の 3 回分だけを assert する）。
  - port からの set は、すべての half への 3 回分を一度に queue に入れる。ZMK 自身の thread が、
    1 つにつき 1 回の GATT write で、それを出していく。一杯の queue への put は、
    空くのを最大 100 ms 待ち、その後、最も古い command を捨てる。
  - ZMK の既定の 5 では、応答しなくなった half が出ていくのを止めると、1 つ目の half の slot 0-1、
    つまり目に見えるものが失われる。palette が収まれば、set が待つことは決して無く、止まっても失うのは、
    その前に queue に入っていたものだけになる（ソースの header。空いている link では、
    5 でも何も失わない）。
  - `LANTERN_PALETTE_SLOTS` を変えると、この必要な数と、settings の値の大きさが変わる。
    変更をまたいで flash した device は、host がもう一度送るまで、その値を無視する。
- **再送は half の電池の報告に乗せる**（`zmk_peripheral_battery_state_changed`。
  だから `CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING` を assert する）。
  ZMK の split central は、half の接続について自分の event を上げず、（再）接続の後の報告が、
  上げる唯一のしるしになる。
  - 0 の報告も、ほかと同じに数える。ZMK は、切断のときも電池が空のときも同じ 0 を送り、
    いなくなった half に送ったものは捨てる（呼び出しごとに、central の log に "Source not connected" が
    1 行出る）。
  - palette と pick の送信は、それぞれ 1 秒待って、discovery が終わるのを待つ。half が保存するのは、
    変わった palette か pick だけである。
- **pick は build したものの中から選び、host が送ったものを決して隠さない**（仕組みは `src/pick.c`、
  それを使うのは `src/effect.c`、`src/intro.c`、`src/tempo.c`）。
  - effect: half は、effect の pick の bit のうち、自分の image が build するものを、
    順に重ねてすべて描く。pick が保存されていないか、その bit が 1 つも build されていなければ、
    既定のものを描く（`LANTERN_EFFECT_DEFAULT`。build した effect の 1 つで、assert する。
    conf の行が無ければ、stain を build していれば stain、なければ choice の順で最初に
    build したもの）。
  - intro: intro の pick の bit のうち、build したもので、表の順で最初のものを再生する。
    無ければ choice の `LANTERN_INTRO_DEFAULT` に従う（conf の行が無ければ、
    star waves を build していれば star waves、なければ bands）。
  - tempo: build していれば、tempo の pick のとおりに動かす（キーの `&tempo 3 0` が残すように、
    両方の状態が入っていれば on）。pick が保存されていないか、どちらの状態も入っていなければ、
    `CONFIG_LANTERN_TEMPO_DEFAULT` に従う。
  - device は host の bit を、自分の表が知らない bit（新しい image のもの）も含めて、
    送られたとおりに保存する。だから port は、送られた pick を、自分の知っている名前で答える。
    1 つも知らなければ `effect none`、`intro none`、`tempo none` と答える（word だけだと問い
    合わせになり、echo する host との間で loop になる）。後で多くを build した image を flash すれば、
    その bit は表示される。
  - どの device でも断り、何も保存しないもの: 空の pick と、`0xFFFFFF` より大きい色。
    argument の範囲も wire format である。mask の bit とは違い、新しい central からの、
    範囲を超えた色は、ここでは pick 全体を捨てさせる。load で無視するもの: 大きさの違う保存値、
    空の mask、範囲を超えた色。
  - central の port は、bit が 2 つある intro の pick（`one intro at a time`）と、
    両方の bit がある tempo の pick（`on or off, not both`）を断る。検査をするのは
    `lantern_pick_send()` なので、キーの binding は押されたとおりに保存される。
  - 失敗した保存は log に出し、やり直さない。次の変更が保存し、それまでの boot は、
    前の pick に全体で戻る（色ができる前の mask と同じ）。
  - effect の pick が変わると、hit（`lantern_keys_effect_changed()`）と stain の dye を消し（frame が、
    自分の描いた pick と色を比べる）、palette は決して消さない。intro の pick の変更は、
    次の boot light がそれを読むまで、tempo の pick の変更は、次の frame まで、何も起こさない。
  - stain の bit は thin ring を dye 付きで描き、thin ring の bit は ring だけを描く。
  - **pick の色は、どの effect にも、描く元の shade として届く**（`src/keys.c`）。
    色があれば `effect_shades` はその 1 色だけになり（stain の dye では picture の level）、
    frame の shade の代わりに、表の項目の `picture` と `draw` に渡す。picture は frame の
    shade のままにする。0 なら frame の shade を渡すので、色の無い frame は前と同じになる。
    だから effect が色を自分で読むことは決して無く、新しい effect がそのためにすることも無い。
    pick が無ければ、色は `CONFIG_LANTERN_EFFECT_COLOUR`（既定は 0）になる。
- port（`src/port.c`）は central のもの、つまり keymap が動く device のものである。
  port が呼ぶ送信（`src/pick.c`、`src/palette.c`）と effect-next のキーも同じ。
  条件は Kconfig でも C でも `!ZMK_SPLIT || ZMK_SPLIT_ROLE_CENTRAL` で、ZMK 自身の書き方である（その
  `app/src/studio/Kconfig`、`app/src/pm.c`）。再送は split の central だけのもので
  （`ZMK_SPLIT_ROLE_CENTRAL`、`src/send.h`）、ZMK の binding の event に source があるのは
  split だけである（`src/local_event.h`。palette、pick、hit、layer のための event を作る）。
  - 1 つの device には UART の callback が 1 つしか無いので、どの word（palette のもの、pick のもの）
    も 1 つのファイルで読む。port の rate には決して触らない。1200 baud は zmk-vfx-beacon の
    bootloader への入口、2400 はその画面の dump で、どちらも CDC driver の rate の callback を使う。
    このファイルは UART の割り込みの callback で、canon の image では、ほかに設定するものが無い。
  - USB 越しの ZMK Studio も、POST_KERNEL でその callback を設定し、APPLICATION の port がそれを置き
    換えてしまう。だから `CONFIG_ZMK_STUDIO_TRANSPORT_UART` があれば、`CONFIG_LANTERN_PORT` は既定で
    off になり、`ports[]` は、選ばれた `zmk,studio-rpc-uart` を外す。
    - 2026-12-24 に build しただけで、実機では動かしていない。Studio があると、
      Corne の左 half は既定で port が無く、`CONFIG_LANTERN_PORT=y` なら自分の overlay の port だけを
      読む。Imprint の左 half は、ただ 1 つの CDC ACM の port が Studio のものなので、
      BUILD_ASSERT で止まる。
  - **callback は USB device の work queue（stack は 1 KiB）で動き、byte を集めるだけである**:
    完全な行は message queue を通って system work queue に渡り、parse、behavior、返事はそこで動く。
    behavior の経路の stack frame は、USB の queue の stack に余裕を持って収まらないからである（Opus の
    review、2026-10-19）。
  - word は 1 つの表 `words[]` にある。4 つ目の pick は、そこに自分の行を、`LINE_LIMIT` に自分の数を、
    長さの検査に自分の名前を足す（`NAME_FITS_`。エラーが名前を並べるところでは `UNKNOWN_FITS_` も）。
  - 返事が命令になることは決して無い。返事の形をした行は無視するので、echo する host が loop を
    始めることはできない。settings が load される前は、命令にも問い合わせにもエラー `not ready` を返す。
    port は自分の settings の commit handler（`lantern/port`、key は無い）を持ち、
    それが動くまで `handle()` が断る。
- **新しい effect の手順は `src/effect.h` の header に、その項目の契約は `src/frame.h` の
  header にある**: 行の bit と名前は決して変えず、effect のために `src/keys.c` を変えることも決して
  無い。新しい effect は、README の effect の表（`#the-effects-table`）にも自分の行を足す。
  README で effect の名前と mask を並べているのは、この表だけである。beams、heatmap、pinwheel、
  bars は、寿命に盤面の項が無い: beams が消えるまでの時間は half の間の隙間に合わせてあり、
  heatmap の寿命は最も熱いキーが冷めるまで、pinwheel の寿命は羽根が 1 回転するまで、
  bars の寿命は棒が下がり切るまでである。
- **新しい intro の手順は `src/intro.h` の header に、その項目の契約は `src/frame.h` の header にある**:
  intro のために `src/keys.c` も `src/on_usb_power.c` も変えない。intro を 1 つも build しなければ
  （`CONFIG_LANTERN_INTRO_BANDS=n` で、ほかも無い）、boot light は無い。
- **盤面の寸法を読む init は、`lantern_board_measure()` を自分で呼ぶ**（`src/board.c`、
  宣言は `src/frame.h`）。star waves の `depth_init()` がそうしている。同じ priority の init の順は
  linker が決めるので、盤面自身の init（`board_init()`）のほうが後に動くことがある。
- **effect は picture を決して暗くせず、1 つの frame が引く電流は CAP を超えない**（`src/keys.c`）:
  effect は LED を picture から自分の色に近づけ、cap は、超えた分を effect が明るくした分からだけ取る。
  - CAP は、白い picture に、full scale の白いキー 2 つ分（`CAP_KEYS`）を足したもので、推定で約 380 mA。
    白い picture だけを cap にすると、白か灰色の band で effect に余地が無くなった（Opus の review、
    2026-10-20）。
  - cap は `CONFIG_LANTERN_BRIGHTNESS` から数える。picture 自身の明るさ
    `CONFIG_LANTERN_PICTURE_BRIGHTNESS` は、多くてもその値である（Kconfig の range と BUILD_ASSERT）。
    もっと明るい静止した picture は cap を超え、余地が負になりうるからである。
  - effect が full scale まで使うのは、picture の 2 倍の明るさが、実機でキーキャップの下に
    見えなかったからである（canon t-6ttk、2026-10-21。その後やめた press glow で見た）。
    intro も同じ cap の下で、黒い picture の上に描く（timer と cap は `CONFIG_LANTERN_FRAMES` のもので、
    effect の engine と intro がそれを select する）。
  - effect と intro は ZMK の low priority queue で動く。その 768 byte の stack は ZMK の電池の
    sampling と共用で、half では MPU guard も守らない。だから整数だけを使い（effect の距離と intro の
    深さは、整数の平方根で求める）、大きいものはすべて static にする。
  - hit は打鍵の番号（60 を法とする。どの shade の数でも割り切れる）を持つ。effect はこれで、
    番号が一周するところでも飛ばさずに、打鍵ごとに palette の次の shade を渡せる。
  - **stain の dye は frame の thread だけのものである**（`stains[]`。ring を描くところで書き、
    effect の前に picture に当て、stage か pick が動いたときと blank で消す）。ほかには何も、
    これを読み書きしない。
  - **scatter を撒くのも low priority queue の上である**（`scatter_work`。light が仕掛け、
    点灯中は自分を仕掛け直す delayable な item）。だから frame が撒きかけの表を読むことは決して無い。
    blank は何も cancel しない。light の仕掛け直しと競った cancel が、item を queue にも timer にも無い
    状態にしうるからである（Opus の review、2026-10-21）。LED が消灯しているのを見た tick は、ただ戻る。
    light の撒き直しは、ふつう light の frame より先に queue に入り、直前の blank の frame がまだ
    残っていれば、その後ろになる。
- **split link の latency は half の規則で決め、half で ZMK の `PREF_*` には
  決してしない**（`src/latency.c`）: これらの symbol は central にしか無いので、
  電池で動くときの latency は、link が接続のときに持っていた値にする。
  - 要求は同期の HCI command になることがあり、module 自身の work queue で動かして、
    system work queue では決して動かさない。
  - USB で給電される half は、数回断られるとあきらめる（latency 0 は、あればよいというだけのもの）。
    電池で動く half は、link が受け入れるまで求め続ける。latency 0 のまま電池で動く half は、
    すべての event で受信するからである。
  - 接続の最初の 5 s の間、Zephyr が抱えている要求は、その間に電源が変わればもう一度求める。
- Kconfig の symbol を消すか改名するときは、それを設定しなくなる canon の変更と一緒にする。Kconfig は、
  定義の無い symbol への代入で止まるからである。half が 2406809 まで持っていた 5 つの
  `CONFIG_ZMK_RGB_UNDERGLOW_*` の行は、`src/keys.c` への切り替えと一緒に canon の conf から消えた。
  `CONFIG_LANTERN_BOOT_LIGHT_MS` は、intro の表と一緒に消えた（canon t-qvgv）。
  - 名前が同じまま意味の変わる symbol は、警告にしかならない。`CONFIG_LANTERN_INTRO=y` は、
    その変更までは show を、その後は pick を意味する。だから古い行は bands だけを build し、
    node が無いところでは Kconfig の警告が出る。
- **consumer 向けの文章がここに残すもの**（Kconfig の help、binding、README から移した。canon t-e5pa、
  2026-11-10）。
  - 既定値の理由:
    - `CONFIG_LANTERN_BRIGHTNESS` の 16 は、module が strip に描く前に、canon の half で ZMK の
      underglow が出していた値である。Cyboard の stock の明るさ 25 を、その 5 から 50 の範囲に
      当てはめたもの（zmk-keyboards の `boards/shields/imprint/Kconfig.defconfig`）。
    - rail の既定の理由: 29 LED の canon の half は、何もしていないときに、rail が on で 10-18 mA、
      off で 0.79 mA を引いた（2026-09-15、canon #207）。
    - `lantern,rail` の `settle-ms` の既定の 100 は、Cyboard の assimilator-bt board の
      `init-delay-ms` である。
    - star waves の赤・青・緑は、ポケモンの最初のゲームにちなんだ、ユーザーの選択である（canon t-5v1f、
      t-ky8x）。
    - countdown の 1 picture 10 秒は、ユーザーが実機で見て選んだ。1 色 1 分で、
      idle の timeout に色が尽きるものは、止まって見えた（2026-10-20、canon t-x82q）。
    - build したところで stain を既定の effect にするのは、Opus の review の選択である（2026-10-26）。
  - canon t-skdt は、disc の下で `CONFIG_LANTERN_PICTURE_BRIGHTNESS` を半分にすることと、
    picture を image 1 つずつで試し、no picture を選んだ。scatter の 10 秒と、
    `scatter-weights` の 50 20 10 5 5 0（ユーザーが 2026-10-21 に決めた割合）も、ここで決めた。
  - canon の行（canon の config が持つ）:
    - 両 half に、`CONFIG_LANTERN_COUNTDOWN=n` を付けた no picture（t-skdt）、
      `CONFIG_LANTERN_INTRO_DEFAULT_STAR_WAVES=y`（t-qvgv）、
      `CONFIG_LANTERN_EFFECT_DEFAULT_CROSS_RING=y`（t-5hqx）。
    - `CONFIG_ZMK_IDLE_TIMEOUT=300000`。band は 5 本で、左から右へ slot 0..4。
      `positions` は Cyboard 自身の chain の順（t-69g7、上）。
    - `coords` は、keymap-drawer の physical layout である canon の `imprint.json` を 100 倍したもの。
      それぞれのキーの左上の角の座標である。どのキーも 1 unit で、回転したものは無いので、
      中心とのずれはどれも同じになる。
    - conf に色は無く（host がその日の palette を渡す。t-0967）、keymap に pick のキーも無い（host が
      選ぶ）。
    - host は canon の `scripts/dongle.py palette`（t-k9e9）、`effect`（t-5hqx: 毎日の run が、
      flash せずにその日の effect に変える）、`intro`（t-qvgv）、`tempo`（t-6ttk）である。
  - canon の盤面（58 キー、最も離れた 2 つは 16.8 unit）では、crossing ring の寿命は設計どおりの
    1.6 s で、盤面を渡りきるのに 1.48 s かかる（`imprint.json` と `src/effects/cross_ring.c` からの
    計算、2026-11-10）。親指の cluster は、最下段と内側の列から半 unit ずれていて、
    beams では half ごとに 3 キーの行が 2 つと 2 キーの列が 3 つになる。2 つの cluster は行を共有する。
- **コードのコメントがここに残すもの**（zmk-vfx-lantern#104 が `src/` と `scripts/harness/` から移した。
  2026-12-24）: ユーザーの選択、測ったもの、数の理由になった欠陥。
  - ユーザーの選択: boot light は、no picture の下でも再生し（2026-10-19、canon t-6ttk）、
    ケーブルを挿したときにも再生する（canon t-5v1f）。star waves の最初の script は、
    白い burst と虹で終わっていた。赤・青・緑と関係が無いので、ユーザーが 2026-10-22 に外した。
    星の白い頭は 2026-10-27 に無くした（canon t-ky8x）。同じ日に、同じ速さで scene を増やす flow が
    入った（canon t-x46t）。
  - `src/hits.c`: ring は 8 hit から 16 hit に増えた。8 では、crossing ring の下で毎秒 5 打鍵までしか
    持てなかったからである（2026-10-26。2026-11-02 もそのままにした。canon t-gwsw）。
    build した中で最も長い寿命だけで消した hit は、262 s 後に新しい打鍵として読まれた（2026-10-26）。
    18 bit で持った拍も同じことを起こし、tempo が 1.5 倍の速さになった（2026-11-02。今は 32 bit）。
  - `src/effects/`: disc の寿命が短すぎて、遠いキーが消えていく途中で黒くなった（2026-10-26）。
    water の波は、キー 2 unit から 3 unit に広げた。2 では点滅する市松模様に見えたからである
    （2026-10-26）。heatmap の最初の版は、数えた最も新しい番号を持っていて、
    打鍵を取りこぼした（2026-11-02）。half が自分のキーだけで温まるのは、設計の選択である（2026-10-28、
    canon t-6ttk）。
  - `src/on_usb_power.c`: settle の間にケーブルを抜いて挿すと、LED の電源が立ち上がる前に最初の frame が
    出た（2026-10-21、canon t-gwsw）。
  - disassembly から読んだもので、device では測っていない: 1 frame の平方根は、
    8 hit で約 0.7 ms かかる（2026-10-21。16 hit では測っていない）。latency の要求は、
    stack を約 0.7 KB 使う（2026-10-20）。`intro_led()` の local は、star waves の最初の script で
    24 byte、2 つ目で 40 byte になる。
  - 2026-10-19 に ZMK 4dd95d78 のソースから読んだもの: run queue が 5 だと、
    捨てられるのは 1 つ目の half の slot 0-1 である。palette が失われうることを認めたのは canon の選択で
    （t-0967）、hit と crossing ring についても同じである（t-6ttk）。
- 実機での検証は canon でする。flash は canon の `scripts/flash-dongle.sh imprint_left` /
  `imprint_right`（データ通信のできるケーブル、USB の給電）で行い、`--logging` の image の行は
  `dongle.py log` で読む。palette の設定と問い合わせは `dongle.py palette` で、
  pick は `dongle.py effect`、`intro`、`tempo` でする。
  - `tools/lantern_port.py --name "Imprint Dongle" <word> ...` でもできる。2026-11-08 に、
    これで canon の Imprint Dongle（f29e307 の pin の image）に試した（canon t-t63a）。
    - 3 つの pick を問い合わせた（`intro none`、`tempo none`、`effect thin-ring`）。
      prelude を足す前と後の両方で行った。
    - でたらめな名前には `effect error: no such effect (the names: effect?)` が返り
      （zmk-vfx-lantern#99 からは、返事が名前を並べる）、exit 1 だった。`effect none` は使い方の
      誤りとして exit 2、firmware が読まない word は timeout して exit 1 だった。
    - 最初の草稿は、port が 2 つある device（同じ Mac につないだ別の ZMK の device）
      の名前を exit 2 で断った。その後の規則、つまり 1 つの device なら最初の port を使うことは、
      unit test が確かめていて、実機では測り直していない。
    - dongle の palette はその朝のものだったので、set は 1 つも送っていない。
  - 実機についての主張は、ここでも task の本文でも日付を持つ。README のものは日付を持たない（README は
    consumer のもの）。
- **実機の記録（hardware record）**。この module が動いたただ 1 台のキーボード、
  canon の Cyboard Imprint のもの。両 half の build は、ZMK の `main` と Cyboard の `zephyr-4.1` に
  対して通っている（CI と、patch を当てた canon 自身の tree、2026-10-19）。
  - USB の規則と boot light、両 half（canon #263、2026-10-19）: 電池では boot light の後に消灯。
    挿すと点灯、抜くと消灯し、half ごとに独立。ケーブルにつないだままの boot では、点灯したまま。
  - idle の規則（`CONFIG_LANTERN_OFF_WHEN_IDLE`）、右 half、2026-10-19: `CONFIG_ZMK_IDLE_TIMEOUT` を
    20 s にした canon の logging の build で、ケーブルにつないだまま触らずにおくと `dark: idle`、
    次のキーで `lit: usb powered`。5 分の製品の image は canon のもの（canon の t-0y3a）。
  - palette、2026-10-19、両 half と Imprint Dongle に canon の logging の image（当時の slot 0 は ZMK の
    underglow を通っていた）:
    - `dongle.py palette` 1 回で、split 越しに両 half が変わった（どちらも `stored` と `applied` を
      log に出した）。
    - ケーブルにつないだまま reboot した half は、0.3 s で settings の slot 0 を当て、
      1.8 s で central の再送を受け取った。
    - 新しく flash して palette を保存していない half は、boot の 1.7 s 後に、再送で palette を得た。
    - central を reboot すると、2 s 以内に両 half に再送した。
  - module が描く bands（`src/keys.c`）、両 half、2026-10-20、canon #271 の image:
    half が電池で動く間に host が設定した palette の 5 本の band が、それぞれを挿したときに出た
    （canon t-0967）。
  - countdown（`CONFIG_LANTERN_COUNTDOWN`）、両 half、2026-10-20、canon の試用の image（5 色の
    palette）: 最後のキーから 10.000 s ごとに新しい picture が出て、5 つごとに bands に戻った。
    キーを打つと bands に戻り、ZMK の timeout で `dark: idle` になった。boot の後に挿したケーブルは、
    キーの時計が示す stage で点灯させた（canon t-gsm2、t-x82q）。
  - effect、両 half、中継は Imprint Dongle（2026-10-21 から 2026-10-26 は、canon の試用の image で
    effect を 1 つずつ。その後は、pick のある製品の image、2026-10-26）。どれも、
    ユーザーが見て OK とした（canon t-6ttk、t-5hqx）。
    - thin ring、disc、stain、split を越えて入ってくる crossing ring。
    - beams（2026-10-26、canon の製品の conf に `CONFIG_LANTERN_BEAMS=y` を足し、
      dongle の port から pick `beams` を送った）。
    - water（2026-10-27、同じやり方で `CONFIG_LANTERN_WATER=y` と pick `water`、両 half）。
    - dart（2026-10-27、同じやり方で `CONFIG_LANTERN_DART=y` と pick `dart`、両 half。
      bar は split を越えて走ってきた）。
  - intro の pick（2026-10-27、dongle と両 half に、canon の pin の image（4cafe59）、canon t-qvgv）:
    最初は `intro none`。half にケーブルを挿すと、`intro bands` では bands が約 1 秒、
    `intro star-waves` では赤・青・緑の 10 秒が再生された。どちらも、ユーザーが見て答えた。
  - pick の色（2026-10-27、dongle と両 half に、canon の pin の image（3b6c21e）、canon t-rgp5）:
    `effect stain FF0000` は赤く染め、`effect stain` は palette の色に戻した。保存された pick は、
    色ができる前の image からの flash の後も残った。
  - layer keys と layer（2026-10-28、dongle と両 half に、canon の試用の image（959f194）、
    half に `CONFIG_LANTERN_LAYER_KEYS=y`、pick は `layer-keys` だけ、canon t-6ttk）:
    layer を押さえると、そのキーがその layer の色で点灯した。ユーザーが見て OK とした。
    状態は relay の queue から送られた（`src/relay.c`）。
  - wake と、relay の queue からの hit（2026-11-02、canon t-6ttk）。両 half に、
    canon の試用の image（zmk-vfx-lantern#34、ef90f08 として
    merge した）、`CONFIG_ZMK_IDLE_TIMEOUT=20000`、pick は `cross-ring`、dongle は pin の image。
    - 両 half を timeout より長く触らずにおき、片方で 2 回打つと、2 回目の打鍵の crossing ring がもう
      一方の half に届いた。どちらの向きでも同じ。ユーザーが見て OK とした（log は読んでいない。
      port の ring が持つのは boot の log だけ）。
    - これが直した症状は、数分触らずにおいた half に crossing ring が届かないことで、
      ユーザーが 2026-10-28 に報告した。原因は、log ではなくソースから読んだ。
    - 原因を確かめたのは、host harness の scene（wake のものは `scripts/harness/policy.c` にある）と、
      そのときのセッションの host model である。この model は、ZMK の activity、event manager、
      peripheral の command handler を、本物の module のファイルの上で動かした（2026-10-28 と
      2026-11-01。model は残していない）。
  - heatmap（2026-11-02、dongle と両 half に、canon の試用の image（e470587）、
    half に `CONFIG_LANTERN_HEATMAP=y`、pick は `heatmap` だけ、両 half で打った、canon t-6ttk）:
    ユーザーが見て OK とした。footprints も、同じ日の朝に見て OK としていた（faedf33 の試用の image）
    が、ユーザーが 2 つのうち 1 つを残し、同じ日に heatmap に替えてやめた。
  - tempo（2026-11-02、両 half に、canon の試用の image（4d95faf）、dongle は pin の image、
    pick は `cross-ring`、canon t-6ttk）: ユーザーが見て OK とした。
  - tempo の pick（同じ日、dongle と両 half に、canon の製品の image、aeec40c）:
    flash の後は `tempo none`、その後 `tempo ok off`、`tempo ok on`、問い合わせには `tempo on`。
    half が `off` に従ったかは見ていない。
  - README の `positions` の測り方（2026-12-24、canon の左 half、試用の image 2 つ、canon t-514n）:
    `CONFIG_LANTERN_PALETTE=n` で、conf の 6 色が出た。2 つの image の色から、親指の 6 キーに、
    canon の `positions` と同じ LED の番号が得られた。ほかの 23 キーは、1 つずつは比べていない。
  - 03a2daf の pin の image（2026-12-24、Imprint Dongle と両 half、canon t-514n）:
    `dongle.py check` は 3 つとも `current` と答え、ユーザーは、キーも光も問題ないと確かめた。
  - pinwheel、bars、water（2026-12-27、Imprint Dongle と両 half に、canon の pin の image（2df7502）、
    pick は 1 つずつ、`tempo none`、canon t-514n）: 速く打っても water は点滅しなかった。どれも、
    ユーザーが見て OK とした。
  - 実機で動かしていないもの。README の Status もそう書いている: キーの binding の `&effect`、
    `&effect_next`、`&intro`、`&tempo`。System OFF での、soft off の後の rail（zmk-vfx-lantern#95。
    ZMK のソースから読み、harness の policy の step で確かめた。2026-12-24 のセッションでは外した）。
    USB 越しの ZMK Studio がある central の port（build しただけ）。
  - 手元にそのキーボードが無いもの（canon t-41g7、t-5tyw）:
    - rail の無いときの規則（rail の無い policy の step の build、Corne の check build）。
    - slot の既定と、physical layout から取る位置（harness の 10 キーのキーボード、
      Corne の check build）。
    - README が書くとおりの nice!nano の rail（build しただけ）。
    - split でないキーボード、その port、その送信、hit の無い crossing ring。確かめたのは
      Reviung41 の check build と port の step だけで、ring は combos の step でも確かめた。

## commit、pull request、fleet のファイル

- glyph: `<:code:>[(scope)]<sigil> <subject>`、英語で書く
  （[CONTRIBUTING.md](https://github.com/akira-toriyama/.github/blob/main/CONTRIBUTING.md)、
  code の一覧は `glyph emoji`）。push の前に `glyph lint --range origin/main..HEAD` を動かす。
  `glyph hook install` と `bash ../.github/scripts/picture-ban-check.sh --install-hook` は、
  clone ごとに 1 度動かす。後者は picture ban の pre-commit hook で、この clone の隣にある hub の
  clone から入れる。その clone の場所が変わっていれば commit を失敗させ、入れ直し方を示す。
- public の repository で、Actions は無料の分数を使う。pull request の gate は決定的な検査だけにし、
  有料の API を呼ぶ workflow は決して足さない。
  - `picture-ban`（hub の reusable、caller は `.github/workflows/picture-ban.yml`。canon t-gm39、
    2026-11-08）は、次のものがある pull request を失敗させる。名前か先頭の byte から画像と分かる
    tracked のファイル、sprite pack、sprite の出どころか `sprites/` directory を名指す path、
    16 KiB 以上の binary。
  - これは sprite を持つ repository、canon と zmk-vfx-beacon の禁止で、ここにも置いている。
    だから screenshot も LED の写真も、この public の tree には決して入らない（この repository が
    track する binary は無い）。
- fleet が管理するファイルは、ここでは決して編集しない（akira-toriyama/.github の fleet-sync が、
  その `fleet/` から上書きする）。それは、`grep -rl 'managed by fleet-sync' .github docs` が挙げる
  ファイルと、その行を持たない `docs/commit-convention.md` と `.github/textlint.yml` である。
  ただの `grep fleet-sync` は `picture-ban.yml` も挙げるが、これはこの repository 自身のものである。
- 10 行を超えて変える pull request は、reviewer が `reviewed` label を付けるまで `review-gate` で
  赤のままになる
  （[docs/review-gate.md](https://github.com/akira-toriyama/.github/blob/main/docs/review-gate.md)）。
- `glyph.toml` は `glyph init --gemoji` が作った。編集はするが、決して生成し直さない。
