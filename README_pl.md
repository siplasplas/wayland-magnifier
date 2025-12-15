# Wayland Magnifier

Aplikacja lupy z możliwością zamrożenia powiększonego obrazu dla Linuxa napisana w Qt6/C++.

Używa PipeWire ScreenCast do przechwytywania ekranu - działa na Ubuntu z Wayland i X11.

## Jak działa

1. Uruchom aplikację - pojawi się czarne okno
2. **Kliknij w okno** - pojawi się systemowy dialog z prośbą o zgodę na udostępnienie ekranu
3. **Wybierz ekran** i zatwierdź
4. **Kliknij i przytrzymaj** lewy przycisk myszy w oknie lupy
5. **Ruszaj myszą po ekranie** - w oknie lupy zobaczysz powiększone to, co jest pod kursorem
6. **Puść przycisk myszy** - obraz zostanie zamrożony i pozostanie w oknie lupy
7. **Kliknij i przytrzymaj na zamrożonym obrazie** - celownik podąża za kursorem wewnątrz obrazu
8. **Puść przycisk** - pozycja piksela zostaje ustalona, w pasku statusu zobaczysz kolor i pozycję
9. **Prawy przycisk myszy** - menu kontekstowe z opcjami kopiowania do schowka
10. Aby przechwycić nowy obszar - kliknij i przeciągnij poza okno aplikacji

## Wymagania

- Qt6 (Core, Gui, Widgets, DBus)
- PipeWire (libpipewire-0.3-dev)
- CMake >= 3.16
- Kompilator C++ z obsługą C++17

## Instalacja zależności (Ubuntu 22.04+)

```bash
sudo apt install qt6-base-dev libpipewire-0.3-dev cmake build-essential
```

## Budowanie

```bash
mkdir build
cd build
cmake ..
make
```

## Instalacja (opcjonalna)

### Instalacja dla bieżącego użytkownika (~/.local)

```bash
cd build
cmake -DCMAKE_INSTALL_PREFIX=~/.local ..
make
make install
```

### Instalacja systemowa (/usr)

```bash
cd build
cmake -DCMAKE_INSTALL_PREFIX=/usr ..
make
sudo make install
sudo gtk-update-icon-cache /usr/share/icons/hicolor/
```

Instaluje:
- `wayland-magnifier` - binarka
- `wayland-magnifier-launch` - skrypt uruchamiający (ustawia QT_QPA_PLATFORM=xcb)
- Ikonę w `share/icons/hicolor/scalable/apps/`
- Wpis desktop w `share/applications/`

## Uruchamianie

### Sposób 1: Użyj skryptu uruchamiającego (zalecane)
```bash
./run.sh
```

### Sposób 2: Ręczne uruchomienie

```bash
QT_QPA_PLATFORM=xcb ./build/wayland-magnifier
```

> **Uwaga:** Aplikacja wymaga uruchomienia w trybie XWayland (`QT_QPA_PLATFORM=xcb`) ponieważ:
> 1. PipeWire ScreenCast wymaga portalu XDG do przechwytywania ekranu
> 2. Pozycja okna (potrzebna do mapowania kursora) jest dostępna tylko na X11/XWayland

## Sterowanie

### Przechwytywanie ekranu
- **Lewy przycisk myszy (klik)**: Pierwsze kliknięcie uruchamia portal i prosi o zgodę
- **Lewy przycisk myszy (przytrzymaj) + ruch poza okno**: Przechwytywanie z ekranu
- **Lewy przycisk myszy (puść)**: Zamroź obraz

### Inspekcja zamrożonego obrazu
- **Lewy przycisk myszy (przytrzymaj) wewnątrz okna**: Celownik podąża za myszą
- **Lewy przycisk myszy (puść)**: Ustala pozycję piksela
- **Prawy przycisk myszy**: Menu kontekstowe (kopiuj RGB/pozycję do schowka)
- **Ctrl+C**: Kopiuj kolor w formacie #RRGGBB

### Przełączanie trybów
- **Podczas inspekcji, przeciągnięcie poza okno**: Przełącza na przechwytywanie
- **Podczas przechwytywania, wejście do okna**: Zamraża i przełącza na inspekcję

### Pozostałe
- **Scroll wheel** lub **+/-**: Zmiana powiększenia (działa też na zamrożonym obrazie)
- **Alt + Lewy przycisk myszy + przeciąganie**: Przesunięcie okna lupy
- **Q** lub **Esc**: Wyjście z aplikacji

## Funkcje

- Przechwytywanie ekranu przez PipeWire ScreenCast (bezpieczne, z zgodą użytkownika)
- Powiększanie pikseli pod kursorem myszy w czasie rzeczywistym
- Zamrażanie obrazu po puszczeniu przycisku myszy
- **Pasek statusu** z informacjami:
  - Podgląd koloru (swatch)
  - Kolor w formacie HEX (#RRGGBB)
  - Kolor w formacie dziesiętnym (R, G, B)
  - Pozycja piksela na ekranie
  - Aktualne powiększenie
- **Inspektor pikseli** - kliknij i przytrzymaj na zamrożonym obrazie aby wybrać piksel
- **Menu kontekstowe** z opcjami kopiowania do schowka:
  - Kopiuj RGB (#RRGGBB)
  - Kopiuj RGB (R, G, B)
  - Kopiuj pozycję
- Siatka pokazująca granice pikseli
- Obsługa HiDPI (skalowanie ekranu)
- Okno zawsze na wierzchu
- Interaktywna zmiana zoomu

## Architektura

Aplikacja składa się z trzech głównych komponentów:

1. **ScreenCastPortal** - komunikacja z portalem XDG przez DBus, obsługa zgody użytkownika
2. **PipeWireStream** - przechwytywanie ramek wideo z PipeWire
3. **WaylandMagnifierWindow** - interfejs użytkownika, powiększanie i wyświetlanie

## Różnice od standardowej lupy

- Nie śledzi automatycznie ruchu myszy
- Wymaga aktywnego przytrzymania przycisku myszy aby śledzić
- Pozwala zamrozić obraz i analizować go w spokoju
- Dwa tryby pracy z przytrzymanym przyciskiem:
  - Wewnątrz okna: inspekcja zamrożonego obrazu
  - Poza oknem: przechwytywanie z ekranu
- Inspektor pikseli z odczytem koloru RGB i kopiowaniem do schowka
- Idealna do precyzyjnego badania pojedynczych pikseli
- Działa na Wayland (przez portal, z zgodą użytkownika)

## Licencja

Projekt dostępny na licencji MIT - zobacz plik [LICENSE](LICENSE).

## Podziękowania

Ten program został napisany z dużą pomocą [Claude](https://claude.ai) i [Claude Code](https://claude.ai/claude-code) - asystenta AI od Anthropic.
