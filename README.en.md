<div align="center">

<img src="docs/icon.png" width="128" alt="Marekovo CNFko icon">

# Marekovo CNFko

[Slovensky](README.md) | **English**

**Dark mode for D2000 CNF.** One small `.exe`, nothing to install.

[**Download the latest version**](https://github.com/Maclogger/marekovo-cnfko/releases/latest)

<img src="docs/main-window.png" alt="The CNF main window, dark on the left and normal on the right">

</div>

## How to use it

1. Download `Marekovo.CNFko.exe` from the [latest release](https://github.com/Maclogger/marekovo-cnfko/releases/latest).
2. Run it on the computer where CNF runs. If you use remote desktop, that is the remote computer.
3. Every open CNF turns dark, and so does any CNF you open later.

| I want to | Do this |
|---|---|
| Switch the colours | Click **Dark mode: ON/OFF** in the CNF menu bar |
| Turn it off completely | Click the program's icon next to the clock and choose **Exit** |
| Update it | Exit, replace the file, and run the new one. CNF can stay open |
| Remove it | Exit and delete the file |

After **Exit**, CNF goes back to its normal look without a restart.

<div align="center">
<img src="docs/dialog.png" width="720" alt="The New object window in dark mode and in the normal look">
</div>

## Is it safe?

- It changes only how CNF looks on your screen. It does not change D2000 files, the server or your objects.
- It affects only the CNF windows in your own Windows session, not those of other people on the same server.
- It does not connect to the internet.
- It runs inside CNF, so a bug in it could crash CNF. **Save your work before you try it for the first time.**
- The `.exe` is not signed, so Windows or an antivirus may warn about it. At work, ask your IT department first.

## Known limits

- Only 64-bit CNF is supported. This program was tested with CNF 26.0.82. The same dark colours were also tried in
  CNF 21.1.73.
- The toolbar and side panels of the ESL editor stay white.
- A few black icons are hard to see on the dark background.
- When you choose colours in schemes, switch dark mode off first.
- If CNF runs as administrator, run this program as administrator too.

Found a problem? [Open an issue](https://github.com/Maclogger/marekovo-cnfko/issues) and add your CNF version and a
screenshot. Hide any customer data in it first.

## How it works

```
Marekovo CNFko.exe ──loads a small DLL into──> CNF
        │                                       │
        └── when it ends, even by a crash ──> the DLL restores the normal look
```

When CNF asks Windows for a colour, the DLL answers with a dark one. It also repaints the parts that CNF draws itself,
such as the drop-down menus.

| File | What it does |
|---|---|
| `src/launcher.cpp` | The program next to the clock: finds CNF and loads the DLL into it |
| `src/dark-dll.cpp` | Starts and stops the dark mode inside CNF |
| `src/dark-mode.h` | The dark mode itself |
| `src/hooks.h` | Helpers for changing Windows functions |

## Build it yourself

You need Linux. `./build.sh` downloads the compiler on first use and creates `dist/Marekovo CNFko.exe`.

To release a new version:

1. Change the number in `VERSION` and describe the changes in [CHANGELOG.md](CHANGELOG.md).
2. Run `./build.sh` and test the program.
3. Commit, tag and publish it:

   ```bash
   git tag -a v1.1.0 -m "Marekovo CNFko 1.1.0"
   git push --follow-tags
   gh release create v1.1.0 "dist/Marekovo CNFko.exe"
   ```

## Credits

Function hooks use [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu
([licence](third_party/minhook/LICENSE.txt)).

This is an unofficial personal project. D2000 is a product of Ipesoft.
