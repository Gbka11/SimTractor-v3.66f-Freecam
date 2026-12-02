# freecam.asi - wolna kamera do SimTractor 3.5 (V3.66f)

*English: [README.md](README.md)*

Swobodnie latajaca kamera po mapie w normalnej rozgrywce. Mozesz obejrzec farme z gory, sprawdzic odlegle pola albo zrobic zrzuty ekranu.

## Wymagania
* SimTractor 3.5 w wersji **V3.66f** (32-bit).
* Loader ASI do SimTractor V3.66f (osobne pobranie: https://github.com/Gbka11/ASI-loader-for-SimTractor-V3.66f).

## Instalacja
1. Wrzuc `freecam.asi` (i opcjonalnie `freecam.ini`) do folderu `mods` obok `SimTractor.exe`.
2. Uruchom gre i wczytaj mape. Log: `mods\freecam.log`.

Odinstalowanie: usun `freecam.asi` i `freecam.ini`.

## Sterowanie (domyslne)
| Klawisz | Dzialanie |
|---|---|
| **Ctrl+Alt+C** | wlacz / wylacz wolna kamere |
| W / S | do przodu / do tylu |
| A / D | w lewo / w prawo |
| E / Q | w gore / w dol |
| + / - (takze = i - w gornym rzedzie) | szybciej / wolniej |
| Shift | chwilowo szybciej (x5) |
| Prawy przycisk myszy + ruch myszy | rozgladanie |

Pojazd nadal reaguje na swoje klawisze podczas dzialania wolnej kamery. Kamera dziala tylko w rozgrywce (nie w menu) i sama sie wylacza przy ekranie ladowania.

## Ustawienia (`freecam.ini`)
Bez komentarzy w liniach z wartosciami; komentarze tylko w osobnych liniach zaczynajacych sie od `;`.

* `Mode` - 0: steruje osobna kamera (`CameraName`, domyslnie `13Cam`); 1: przesuwa kamere, ktorej gra aktualnie uzywa (sprobuj, jesli tryb 0 daje czarny ekran).
* `FarPlane`, `NearPlane` - plaszczyzny obcinania wolnej kamery (0 = bez zmian). Zwieksz `FarPlane` (np. 6000), jesli odlegly teren znika.
* `Speed`, `FastMultiplier`, `MouseSensitivity` - ruch i rozgladanie myszka.
* `LockFov` / `FovDegrees` - stale pole widzenia (0 = kat kamery bez zmian).
* `MaxLookDown`, `MaxLookUp` - opcjonalne limity patrzenia w stopniach.
* `[Keys]` - kody klawiszy wirtualnych dziesietnie. `Toggle` to klawisz, a `ToggleCtrl`, `ToggleAlt`, `ToggleShift` okreslaja wymagane modyfikatory. Unikaj F1-F12: gra ich uzywa.

## Uwagi
* Mod tylko czyta stan klawiatury i pozycje kursora; niczego nie symuluje.
* Czesc interfejsu silnika jest wywnioskowana i sprawdzana w trakcie dzialania; jesli cos jest nie tak, mod sam sie wylacza i oddaje kamere (zobacz `freecam.log`).
* Uzywaj razem z `skyfix.asi`, aby niebo dokladnie podazalo za kamera.

## Kompilacja ze zrodel
W *x86 Native Tools Command Prompt for VS*: `build.bat` albo

    cl /nologo /LD /O2 /MT /EHa freecam.cpp /Fe:freecam.asi user32.lib

## Historia zmian
* **1.3.0** - pierwsze wydanie publiczne: kod i dokumentacja po angielsku, domyslny skrot Ctrl+Alt+C, uporzadkowane logi.
* 1.2.1 - naprawiono rozciagniety i sciemniony obraz przy patrzeniu w dol (wektor "gora" kamery nie byl prostopadly do kierunku patrzenia).

## Autor / wsparcie
Sponge (Gbka). Licencja MIT. Napiwki mile widziane, ale nigdy wymagane: https://ko-fi.com/gbka1
