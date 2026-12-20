# Hydraero Input

A standalone touchscreen input-method engine and on-screen keyboard,
inspired by the behaviour contract proven in DomeHMI's login keyboard
(focus-to-show, field-type-driven layouts, in-field underlined
composition with snapshot restore, candidate paging, long-press
backspace repeat, physical-keyboard parity) but implemented from
scratch as an independent project. No DomeHMI source is copied here;
the dictionary data and generator follow the same maintenance route
(hand-maintained Simplified table, generated header).

## Layers

- `src/PinyinEngine` — pure composition/candidate logic, no widgets.
  Owns the buffer, exact-match-first candidate ordering (declaration
  order = frequency), paging, commit/cancel semantics.
- `src/KeyboardPanel` — the touch panel widget: five-row QWERTY grid,
  中/EN language toggle, symbol layer, candidate bar with paging,
  Shift/Caps, backspace auto-repeat, field-type layout families
  (full / narrowed alphanumeric / digits).
- `src/PinyinData.h` — generated dictionary table (see below).
- `src/main.cpp` — demo host wiring one panel to a few fields.

## Dictionary

`scripts/gen-pinyin-data.py` owns `PINYIN_ENTRIES` (frequency order)
and generates `src/PinyinData.h`. Edit the script, re-run it, review
the diff. Data is hand-maintained Simplified Chinese for this product;
no Microsoft/Rime/CC-CEDICT lexicon is bundled (see generator docstring
for the licensing rationale).

## Build

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
        -DCMAKE_PREFIX_PATH="D:/dev/Qt/6.12.1-shared"
    cmake --build build
    ctest --test-dir build

Requires Qt 6 (Core/Gui/Widgets/Test) and a C++17 compiler.
