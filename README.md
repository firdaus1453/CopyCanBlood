# CopyCan

A small clipboard history for Windows, macOS and Linux, written in [Blood](https://github.com/anomalyco/blood).

It sits in the tray or menu bar and remembers the last 50 texts you copied. Press the shortcut, pick one, and paste it.

![The CopyCan menu on Linux](assets/linux-menu.png)

This is the Blood rewrite of [CopyCan](https://github.com/firdaus1453/CopyCan), the Swift app for macOS. It reads the same history file, so your history carries over.

> [!WARNING]
> Blood is an early pre-alpha language, and this app is new. Expect rough edges.

## Use it

| | Shortcut | Needs |
|---|---|---|
| Windows | `Ctrl` `Shift` `V` | Windows 10 or 11, 64-bit |
| macOS | `⌘` `⇧` `V` | macOS 15 or newer |
| Linux | `Ctrl` `Shift` `V` | GTK 3, and X11 or XWayland |

The shortcut opens the menu at the mouse pointer. So does clicking the tray icon. Picking a text puts it on the clipboard and moves it to the top of the list; then paste it as usual.

The shortcut belongs to CopyCan while it runs, so `Ctrl+Shift+V` no longer means "paste without formatting" or "paste" in a terminal.

### Install

Packages are built for every version tag, on the [releases page](https://github.com/firdaus1453/CopyCanBlood/releases). They are not signed by a paid certificate, so Windows and macOS warn the first time.

- **Windows:** unpack the `.zip` and run `CopyCan.exe`.
- **macOS:** open the `.dmg` and drag CopyCan to Applications. If macOS refuses to open it, allow it in *System Settings → Privacy & Security*.
- **Linux:** `tar -xzf CopyCan-linux-x64.tar.gz -C ~/.local`, then run `copycan`.

### Linux notes

- On Wayland, CopyCan runs through XWayland. The shortcut then only works while an X11 window has the focus, so use the tray icon instead.
- GNOME shows tray icons only with the AppIndicator extension, which Ubuntu includes. Installing `libayatana-appindicator3-1` gives the best tray icon.

## 📊 Performance

| Metric | Windows x64 | Linux x64 | macOS arm64 |
|---|---|---|---|
| Binary size | 640 KB | 242 KB | 306 KB |
| Memory | 10.6 MB | 28.7 MB | 29.0 MB |
| Idle CPU | 0% (none measured in 8 seconds) | 0% (none measured in 8 seconds) | 0.62% |
| Refresh | No polling: the system reports each copy | No polling: the system reports each copy | Every 500 ms |

Next to the [Swift CopyCan](https://github.com/firdaus1453/CopyCan), on the same Mac and both built for Apple Silicon only:

| Metric | Blood | Swift |
|---|---|---|
| Binary size | 306 KB | 123 KB |
| Memory | 29.0 MB | 28.6 MB |
| Idle CPU | 0.62% | 0.62% |
| From copy to saved | 333 ms | 304 ms |

macOS does not report copies, so both apps look every 500 ms, and the time from copy to saved is mostly that wait.

Measured on GitHub's `windows-2025`, `ubuntu-24.04` and `macos-15` machines on 29 December 2026 with a full history of 50 texts of 1 KB each, as the median of three rounds. Linux memory includes the GTK libraries that other apps share.

The work behind one copy, on Linux with the same full history:

| Step | Time |
|---|---|
| Add a text and drop the oldest | 0.4 µs |
| Build the menu | 20 µs |
| Encode the file | 2 µs |
| Read the file at startup | 5 µs |

Every build repeats these measurements and shows them in its [summary](https://github.com/firdaus1453/CopyCanBlood/actions). To run them yourself:

```sh
blood bench                                # the steps
python3 bench/app.py Blood=./copycan       # the running app; it takes over the clipboard
```

## Your data

Everything stays on your computer. The history is plain text in `.clipboard_history.txt` in your home folder. **That includes passwords, if you copy them.** On macOS and Linux only your user can read the file. *Clear History* empties it.

## Build it

Install Blood 0.0.26 as its [README](https://github.com/anomalyco/blood#get-started) describes. On Linux, also install Clang and GTK's headers (`sudo apt install clang libgtk-3-dev`). Then:

```sh
blood test
blood build copycan.main -o copycan     # copycan.exe on Windows
```

`tests/` holds a script per system that starts the built app and copies, picks and clears texts in it.

To publish a release, push a tag such as `v0.1.0`, or publish one with a new tag on the releases page. The packages are added when the builds pass.

## How it is put together

| File | What it does |
|---|---|
| `history.blood` | The list of texts, and its file format |
| `app.blood` | Turns clipboard changes and menu picks into history, menu and saved file |
| `shell.blood` | What the app needs from a desktop, as a Blood service |
| `native/` | One C or Objective-C file per system behind that service: clipboard, tray, menu, shortcut |

Blood has no library for tray icons, so `native/` calls each system directly. It makes no decisions; those are all in Blood, where the tests run them against a desktop in memory.

## License

[MIT](LICENSE)
