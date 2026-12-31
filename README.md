<div align="center">

<img src="docs/icon.png" width="128" alt="Ikona programu Marekovo CNFko">

# Marekovo CNFko

**Slovensky** | [English](README.en.md)

**Tmavý režim pre D2000 CNF.** Jeden malý `.exe` súbor, nič sa neinštaluje.

[**Stiahnuť najnovšiu verziu**](https://github.com/Maclogger/marekovo-cnfko/releases/latest)

<img src="docs/main-window.png" alt="Hlavné okno CNF, vľavo tmavé a vpravo pôvodné">

</div>

## Ako ho používať

1. Stiahnite si `Marekovo.CNFko.exe` z [najnovšej verzie](https://github.com/Maclogger/marekovo-cnfko/releases/latest).
2. Spustite ho na počítači, na ktorom beží CNF. Ak pracujete cez vzdialenú plochu, je to ten vzdialený počítač.
3. Všetky otvorené CNF stmavnú, a rovnako aj každé CNF, ktoré otvoríte neskôr.

| Čo chcem | Čo mám urobiť |
|---|---|
| Prepnúť farby | V hornom menu CNF kliknúť na **Dark mode: ON/OFF** |
| Úplne ho vypnúť | Kliknúť na ikonu programu vedľa hodín a zvoliť **Exit** |
| Aktualizovať ho | Ukončiť ho cez **Exit**, nahradiť súbor a spustiť nový. CNF môže zostať otvorené |
| Odstrániť ho | Ukončiť ho cez **Exit** a zmazať súbor |

Po ukončení sa CNF vráti do pôvodného vzhľadu bez reštartu.

<div align="center">
<img src="docs/dialog.png" width="720" alt="Okno Nový objekt v tmavom režime a v pôvodnom vzhľade">
</div>

## Je to bezpečné?

- Mení iba to, ako CNF vyzerá na vašej obrazovke. Nemení súbory D2000, server ani vaše objekty.
- Týka sa iba CNF vo vašom vlastnom prihlásení do Windows, nie CNF kolegov na tom istom serveri.
- Nepripája sa na internet.
- Beží vnútri CNF, takže chyba v ňom môže spôsobiť pád CNF. **Pred prvým spustením si uložte prácu.**
- Súbor `.exe` nie je digitálne podpísaný, preto môže Windows alebo antivírus zobraziť varovanie. V práci sa najprv
  opýtajte IT oddelenia.

## Známe obmedzenia

- Funguje iba so 64-bitovým CNF. Program bol otestovaný s CNF 26.0.82. Rovnaké tmavé farby boli vyskúšané aj v CNF
  21.1.73.
- Panel nástrojov a bočné panely ESL editora zostávajú biele.
- Niekoľko čiernych ikon je na tmavom pozadí zle vidieť.
- Keď vyberáte farby v schémach, tmavý režim najprv vypnite.
- Ak CNF beží ako správca, spustite ako správca aj tento program.

Našli ste chybu? [Nahláste ju](https://github.com/Maclogger/marekovo-cnfko/issues) a pridajte verziu CNF a snímku
obrazovky. Údaje zákazníkov na nej najprv zakryte.

## Ako to funguje

```
Marekovo CNFko.exe ──načíta malú DLL knižnicu do──> CNF
        │                                            │
        └── keď skončí, aj po páde ──> DLL knižnica vráti pôvodný vzhľad
```

Keď si CNF vypýta od Windows farbu, knižnica mu vráti tmavú. Prekresľuje aj časti, ktoré si CNF kreslí samo, napríklad
rozbaľovacie menu.

| Súbor | Čo robí |
|---|---|
| `src/launcher.cpp` | Program vedľa hodín: nájde CNF a načíta doň DLL knižnicu |
| `src/dark-dll.cpp` | Zapína a vypína tmavý režim vnútri CNF |
| `src/dark-mode.h` | Samotný tmavý režim |
| `src/hooks.h` | Pomocné funkcie na úpravu funkcií Windows |

## Vlastné zostavenie

Potrebujete Linux. Skript `./build.sh` si pri prvom spustení stiahne kompilátor a vytvorí `dist/Marekovo CNFko.exe`.

Vydanie novej verzie:

1. Zmeňte číslo v súbore `VERSION` a opíšte zmeny v [CHANGELOG.md](CHANGELOG.md).
2. Spustite `./build.sh` a program otestujte.
3. Uložte zmeny do gitu, označte verziu a zverejnite ju:

   ```bash
   git tag -a v1.1.0 -m "Marekovo CNFko 1.1.0"
   git push --follow-tags
   gh release create v1.1.0 "dist/Marekovo CNFko.exe"
   ```

## Poďakovanie

Program používa knižnicu [MinHook](https://github.com/TsudaKageyu/minhook), ktorej autorom je Tsuda Kageyu
([licencia](third_party/minhook/LICENSE.txt)).

Toto je neoficiálny osobný projekt. D2000 je produkt spoločnosti Ipesoft.
