# Desktop and Home

## Your first session

In the portable kit, run `bash nexus --demo --silent` from the directory containing the launcher. From a source checkout, first follow the project build instructions. The launcher checks for a Makefile and rebuilds the system in a source checkout.

| Task | Control |
|---|---|
| Search apps and demos | Press Ctrl+K or Alt+Space. Enter `bea` and press Enter to launch Beacons. |
| Inspect built-in programs | F12 opens the source library. In search, Ctrl+Enter opens the matching source in Notes. |
| Turn music on or off | F9 toggles music. F10 and F11 change volume. An audio backend is required. |
| Play the album or a melody | In the F8 music panel, use A for album playback or H for the harp. Try the keys 1, 4, 6, 5, 3, 2, 4 and 1. |
| Put a scene on the desktop | In the F8 music panel, V selects Pulse. B in the Scene window sends its canvas to the desktop. |
| Find the drawing editor | Search for `glass`. Use Ctrl+D to duplicate a frame before editing it. |
| Inspect running processes | In the terminal, enter `ps` and `ps PID` with a numeric process ID. |
| Finish the session | Choose shutdown in the NEXUS menu or type `off` in the guest terminal. |

The serial console is useful on a headless host. Run `bash nexus --demo --serial --silent`, enter `help`, then try `demo fib 20`. The expected result is `6765`. The [guest NEX guide](NEX.md) contains a complete programming example.

## A two-file program

On Linux with Python 3, `/proc` and `memfd_create`, open `bash nexus --try examples/turn.nex.zip --silent` from the extracted portable kit. The temporary Home contains two files. Read `main.nex` and `compass.nex` in Notes. The second file uses `@input.nex` from ROM.

In the guest terminal type `build main.nex 6`. The compass reads up and right as 45°. The entry adds 90°, so the result is 135°. Try `run main.elf 3` to request left and right together. The sentinel 360 means that there is no direction. Closing QEMU discards this session's changes.

## Star Garden

Open Ctrl+K, type `garden` and press Enter. The scene named **Звёздный сад** also lives in the F12 workshop. Click in one of eight columns to plant a flower. Its height follows the click. Keys 1 through 8 select a flower and light it up. Use Up and Down to change its height. Space switches between the evening and night palettes. R restores the original arrangement.

Press B to put the running scene on the desktop, or search for `garden wallpaper` to start it there. With music on, the eight voices light up different flowers. Saving the desktop settings remembers the built-in scene. Edits to the flower heights last for the current session. Use `demo garden 1985229328` in the guest terminal for a rising row of blooms.

## Koi Pond

Press Ctrl+K, type `koi` and press Enter. **Пруд кои** also appears in the F12 library. The guest compiles the program in RAM from the copy on the boot image. You can try it even if Home already contains a file called `koi.nex`.

| Action | Control |
|---|---|
| Disturb the water | Click and drag, or press 1 through 8 for eight fixed points |
| Switch between blue water and sunset | Space |
| Start or stop the rain | Enter |
| Return to the first frame | R |
| Pause and resume the scene | P |
| Send it to the desktop | B |
| Bring back the Scene window | Ctrl+F12 |
| Stop the focused scene | Q |

Search for `koi wallpaper` to start directly on the desktop. With music playing, each of the eight voices triggers ripples as its level rises. You can save the built-in wallpaper choice in settings. The current ripples, rain and light settings are temporary.

For a closer look at [the source](https://github.com/i-mperator/NEX/blob/main/examples/koi.nex), select the entry in search and press Ctrl+Enter. In the [offline NEX Playground](https://github.com/i-mperator/NEX/blob/main/docs/playground.md#koi-pond), **Step** advances the same wave calculation one frame at a time.

## Relay

Press Ctrl+K, type `relay` and press Enter. In the 4 × 4 puzzle, each move flips a row and a column. Their intersection changes once. Light all 16 cells. The four green bars show how many lights are on in each row.

- Click a cell, or move with the arrows and press Space. Enter or the **?** button points to a useful move.
- Ctrl+Z or the left arrow button undoes a move. The history holds 64 moves. R restarts the board.
- After solving, press Space or Enter to advance. Keys 1 through 8 select a level. Try `demo relay 42` in the guest terminal for different starting boards.
- In search, Ctrl+Enter opens the NEX source. It uses `match` for the initial layouts and `wait_input()` to sleep between moves.

## Audio and recordings

On Linux the graphical launcher checks for a suitable audio server. Use `--silent` for a session without guest audio, `--audio` to request it, or `--record` to save output under `local/`. Choose only one of these modes. Recording writes to the host even when `--demo` uses a temporary guest disk. Never commit recordings containing personal material.

## Persistent storage

Without `--demo` or `--try`, the launcher creates `local/home.img` on first use and reuses it on later boots. The system image runs in snapshot mode. Home is a separate 1 MiB volume with 32 entries and an 8,192-byte limit per file. The boot disk contains read-only programs and library resources.

Shut down before opening any volume on the host. Work from a copy and keep the original safe. From the kit root use Python 3 to inspect, export and repack a disk.

```sh
python3 tools/home.py list local/home.img
python3 tools/home.py unpack local/home.img exported-home
python3 tools/home.py pack exported-home local/second.img
bash nexus --home second.img --silent
```

Use unused names for the directory and second image. The launcher accepts an existing image name in `local/`. You can list an earlier storage slot with `python3 tools/home.py list local/home.img --slot B`. Snapshot slots 1 through 4 can also be inspected when present. Export recovered files to a separate directory before deciding which version to use.

## Keep a project

Use a separate writable image if you want to keep edits after shutdown. The following example starts in the extracted portable kit. The same commands work in a built checkout if you supply your own `.nex.zip`. Choose unused names for the new disk and archive.

```sh
mkdir -p local
python3 tools/home.py from-project examples/turn.nex.zip local/turn.img
bash nexus --home turn.img --serial --silent
```

At the guest prompt, add a third file. It calls `turn` in `main.nex`, which imports `compass.nex`. Run each line separately and wait for the result `225` before typing `off`.

```text
write half.nex use "main.nex"; fn half(n:u32)->u32{return (turn(n)+90)%360;}
build half.nex 6
off
```

After QEMU exits, back up the image before working with it on the host. List the files and export the entry followed by all its local imports.

```sh
python3 tools/home.py list local/turn.img
python3 tools/home.py to-project local/turn.img edited.nex.zip half.nex main.nex compass.nex
```

The export includes exactly the named sources. It leaves out `half.elf`, unrelated drafts and ROM libraries. The first file is the entry. To select a stored version, add `--slot A`, `--slot B` or the number of an available snapshot. Omitting `--slot` selects the newest valid Home header.

Open `edited.nex.zip` in [NEX Playground](https://github.com/i-mperator/NEX/blob/main/docs/playground.md#work-with-several-files) and run it with input `6`. The CLI equivalent is `node nexc edited.nex.zip --run 6` with the compiler and archive in the same directory. The Home tools transfer text without checking imports or types. Use `--check` in the compiler to catch missing files.

## Troubleshooting

If a file extractor loses execution permissions, use `bash nexus`. If a graphical backend is unavailable, try `--serial --silent`. If a disk is rejected, keep its original bytes, boot a disposable session and inspect a copy with the Home tools. A damaged disk cannot always be recovered.
