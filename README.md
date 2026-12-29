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

## Your data

Everything stays on your computer. The history is plain text in `.clipboard_history.txt` in your home folder. **That includes passwords, if you copy them.** On macOS and Linux only your user can read the file. *Clear History* empties it.

## Build it

Install Blood 0.0.26 as its [README](https://github.com/anomalyco/blood#get-started) describes. On Linux, also install Clang and GTK's headers (`sudo apt install clang libgtk-3-dev`). Then:

```sh
blood test
blood build copycan.main -o copycan     # copycan.exe on Windows
```

`tests/` holds a script per system that starts the built app and copies, picks and clears texts in it.

To publish a release, push a tag such as `v0.1.0`.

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
