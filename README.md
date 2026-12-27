# Bhasagotchi Firmware Template (ESP32-S3)

Starter template for building your own **language-learning pocket pet** on a **Seeed Studio XIAO ESP32-S3 (8MB PSRAM)** + **Waveshare 1.69" ST7789V2 LCD**.

All language data, pet artwork, and personal strings have been stripped and replaced with minimal placeholders so you can fork it cleanly for any language and character.

## What's Inside
- Complete firmware engine (UI, menus, spaced-repetition learning loop, quiz, progress tracking, stat decay, sick/recovery state, buzzer melodies, battery divider ADC, deep/light sleep).
- **`words.h`** — 4 placeholder rows (`word_1`..`word_4`). Replace with your own vocabulary (minimum 4 rows for quiz distractors; `WORD_COUNT` updates automatically).
- **`actions.h`** — 3 placeholder rows each for `FOOD_ITEMS`, `GAME_ITEMS`, and `CARE_ITEMS`.
- **`speech.h`** — Placeholder speech cues referencing `word_1`..`word_4`.
- **`festival.h`** — Single placeholder festival entry.
- **`config.h`** — Neutral `OWNER_NAME` (`"Friend"`) and `PET_NAME` (`"Pet"`), pinout configured for XIAO ESP32-S3.
- **`sprites_src/`** — Clean `64×64` geometric placeholder PNGs for all 10 animation states (`main`, `happy`, `idle_happy`, `food`, `clean`, `play`, `need_hunger`, `need_energy`, `need_clean`, `need_many`).
- **`docs/`** — `connection_map.png`, `wiring.png`, and `wiring_breadboard.png`.

## Quick Start

1. **Swap in your vocabulary & names:**
   - Edit `words.h` (keep `tools/devanagari.txt` synced if using script bitmaps).
   - Edit `actions.h`, `speech.h`, `festival.h`, and `OWNER_NAME` / `PET_NAME` in `config.h`.
2. **Swap in your own `64×64` transparent pixel art:**
   - Replace the PNGs inside `sprites_src/<state>/`.
   - Run `./build.sh assets` to regenerate `sprites/*.h` headers and welcome labels.
3. **Compile & flash:**
   ```bash
   ./build.sh          # compile firmware (XIAO ESP32-S3, OPI PSRAM)
   ./build.sh upload   # compile and flash over USB
   ```

## Pinout Summary (`config.h` & `battery.h`)
| XIAO Pin | Function |
| --- | --- |
| `D0` | Battery voltage divider (2× 220kΩ + 100nF) |
| `D1` | LCD `CS` |
| `D2` | Power slide switch (`INPUT_PULLUP`, RTC wake) |
| `D3` | LCD `DC` |
| `D4` | Passive buzzer (`1kΩ` + `2N3904` NPN) |
| `D5` / `D6` / `D7` | Buttons A / B / C (active low) |
| `D8` / `D9` / `D10` | LCD `SCK` / `BL` / `MOSI` |
| `3V3 → 10kΩ → RST` | LCD reset pull-up (frees `D0` for battery ADC) |

## License
Free to build, modify, and gift for **personal, non-commercial use** — commercial use or reselling isn't permitted (a V2 is in the works!).

- **Firmware & tools (`*.ino`, `*.h`, `build.sh`, `tools/`):** `PolyForm-Noncommercial-1.0.0` (https://polyformproject.org/licenses/noncommercial/1.0.0/)
- **Docs, wiring diagrams & 3D case files (`docs/`, `*.scad`, `*.stl`):** `CC BY-NC-SA 4.0` (https://creativecommons.org/licenses/by-nc-sa/4.0/)
- **Original character art (`Churpi` sprites):** All Rights Reserved (excluded from this template)

See [LICENSE](./LICENSE) for full details.

