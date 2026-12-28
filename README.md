# Keypad Navigator for TWRP/OrangeFox

Use TWRP and OrangeFox with a physical D-pad, on phones without a touchscreen.

<img src="docs/phone-screen.png" alt="TWRP home screen with the yellow focus ring around the Advanced button" width="240">

| Key                                 | Action                                                                  |
| ----------------------------------- | ----------------------------------------------------------------------- |
| Arrows                              | Move the focus ring, scroll lists, change sliders, move the text cursor |
| OK                                  | Tap; hold for a long press                                              |
| OK or Right, held on a swipe slider | Swipe; release early to cancel                                          |
| Clear                               | Erase text, otherwise Back                                              |
| Back, Home, digits, Power           | As labelled                                                             |

## Use

1. Install into the recovery source tree:

   ```
   python3 install.py ~/path/to/tree/bootable/recovery
   ```

   `--check` reports the state, `--remove` well, removes it.

2. Add to the device's `BoardConfig.mk`, then build:

   ```
   TW_KEYPAD_NAV_KEYMAP := 756:172,764:114
   include bootable/recovery/gui/keypadnav.mk
   ```

> [!NOTE]
> `TW_KEYPAD_NAV_KEYMAP` remaps Linux key codes as `from:to`, and may be empty.
> Find your phone's codes with `getevent -l`.

The script expects:

| Key                   | Code               |
| --------------------- | ------------------ |
| Up, Down, Left, Right | 103, 108, 105, 106 |
| OK, Clear             | 28, 14             |
| Back, Home            | 158, 172           |

## Versions

| Source               | Commit    | Installs | GUI files compile | Runs     |
| -------------------- | --------- | -------- | ----------------- | -------- |
| TWRP `android-11`    | `8bd4820` | yes      | yes               | tested   |
| TWRP `android-12.1`  | `5c3d206` | yes      | yes               | untested |
| TWRP `android-10.0`  | `bb4ee71` | yes      | yes               | untested |
| TWRP `android-9.0`   | `90e5d95` | yes      | yes               | untested |
| OrangeFox `fox_11.0` | `d200e60` | yes      | yes               | untested |
| OrangeFox `fox_12.1` | `8d3349a` | yes      | yes               | untested |

"Compile" is a syntax check of the GUI sources against Android 11 headers.

## License

GPL-3.0-or-later
