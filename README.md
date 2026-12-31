<div align="center">

<img src="docs/icon.png" width="128" alt="Ikona Marekovo CNFko">

# Marekovo CNFko

**Slovensky** | [English](README.en.md)

**Dark mode pre D2000 CNF.** Lebo keď o druhej ráno ladíš ESL skript, monitor nemá svietiť ako maják.

[**⬇ Stiahni si najnovšiu verziu**](https://github.com/Maclogger/marekovo-cnfko/releases/latest)

<img src="docs/main-window.png" alt="CNF: vľavo dark mode, vpravo pôvodný vzhľad">

</div>

## Ako na to

1. Stiahni `Marekovo.CNFko.exe`. Je to jeden súbor, nič neinštaluješ.
2. Ulož si prácu v CNF a spusti ho tam, kde beží CNF (pri vzdialenej ploche na vzdialenom počítači).
3. Hotovo, CNF je tmavé.

**Prepnúť farby:** `Dark mode: ON/OFF` v hornom menu CNF.<br>
**Úplne vypnúť:** ikona vedľa hodín → `Exit`. CNF nemusíš reštartovať.

## Dobré vedieť

- Mení iba vzhľad CNF u teba. Servera, objektov ani súborov D2000 sa nedotkne.
- Beží priamo v procese CNF, takže prípadný bug ho môže zhodiť.
- `.exe` nie je podpísaný, takže Windows alebo antivírus môže frflať. V práci sa radšej opýtaj IT.
- Funguje iba so 64-bitovým CNF. Testované na 26.0.82, na 21.1.73 zatiaľ iba samotné farby.
- Ak CNF beží ako správca, spusti tak aj CNFko.
- Panely ESL editora sú zatiaľ biele. Keď vyberáš farby v schémach, dark mode si vypni.

Našiel si bug? [Založ issue](https://github.com/Maclogger/marekovo-cnfko/issues), napíš verziu CNF a prilož screenshot
bez zákazníckych údajov.

<details>
<summary><b>Pre nerdov: ako to funguje a ako si to zbuildíš</b></summary>

<br>

Launcher cez `SetWindowsHookEx` dostane do CNF malú DLL. Tá hookne funkcie ako `GetSysColor`, takže keď si CNF vypýta
od Windows bielu, dostane tmavosivú. Čo si CNF kreslí samo, to DLL prefarbí. Keď launcher skončí (aj keď ho zabiješ),
DLL si to všimne a vráti pôvodný vzhľad.

**Build** (Linux, kompilátor sa stiahne sám):

```bash
./build.sh
```

**Nová verzia:** zmeň `VERSION` a [CHANGELOG.md](CHANGELOG.md), zbuildi, otestuj, commitni a potom:

```bash
git tag -a v1.1.0 -m "Marekovo CNFko 1.1.0"
git push --follow-tags
gh release create v1.1.0 "dist/Marekovo CNFko.exe"
```

Hooky zabezpečuje [MinHook](https://github.com/TsudaKageyu/minhook) ([licencia](third_party/minhook/LICENSE.txt)).

</details>

<sub>Neoficiálny osobný projekt. D2000 je produkt spoločnosti Ipesoft.</sub>
