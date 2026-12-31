<div align="center">

<img src="docs/icon.png" width="128" alt="Marekovo CNFko icon">

# Marekovo CNFko

[Slovensky](README.md) | **English**

**Dark mode for D2000 CNF.** Because when you debug an ESL script at 2 a.m., your monitor shouldn't double as a lighthouse.

[**⬇ Download the latest version**](https://github.com/Maclogger/marekovo-cnfko/releases/latest)

<img src="docs/main-window.png" alt="CNF: dark mode on the left, the normal look on the right">

</div>

## How to use it

1. Download `Marekovo.CNFko.exe`. It's one file, nothing to install.
2. Save your work in CNF, then run the file where CNF runs (with remote desktop, on the remote computer).
3. Done, CNF is dark.

**Switch the colours:** `Dark mode: ON/OFF` in the CNF menu bar.<br>
**Turn it off completely:** icon next to the clock → `Exit`. No need to restart CNF.

## Good to know

- It only changes how CNF looks for you. It doesn't touch the server, your objects or D2000 files.
- It runs inside the CNF process, so a bug could crash CNF.
- The `.exe` isn't signed, so Windows or your antivirus may grumble. At work, ask IT first.
- 64-bit CNF only. Tested on 26.0.82; on 21.1.73 only the colours so far.
- If CNF runs as administrator, run CNFko that way too.
- The ESL editor's panels are still white. Turn dark mode off when you pick colours in schemes.

Found a bug? [Open an issue](https://github.com/Maclogger/marekovo-cnfko/issues) with your CNF version and a screenshot
without customer data.

<details>
<summary><b>For nerds: how it works and how to build it</b></summary>

<br>

The launcher uses `SetWindowsHookEx` to get a small DLL into CNF. The DLL hooks functions like `GetSysColor`, so when CNF
asks Windows for white, it gets dark grey. Whatever CNF draws itself, the DLL recolours. When the launcher ends (even if
you kill it), the DLL notices and restores the normal look.

**Build** (Linux, the compiler downloads itself):

```bash
./build.sh
```

**New version:** update `VERSION` and [CHANGELOG.md](CHANGELOG.md), build, test, commit, then:

```bash
git tag -a v1.1.0 -m "Marekovo CNFko 1.1.0"
git push --follow-tags
gh release create v1.1.0 "dist/Marekovo CNFko.exe"
```

Hooks by [MinHook](https://github.com/TsudaKageyu/minhook) ([licence](third_party/minhook/LICENSE.txt)).

</details>

<sub>Unofficial personal project. D2000 is a product of Ipesoft.</sub>
