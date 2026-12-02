<p align="center">
  <img src="assets/dod3-save-editor-logo.png" width="128" alt="logo">
</p>

<h1 align="center">Drakengard 3 Save Editor · Редактор сохранений Drakengard 3</h1>

A small, clean, MIT-licensed save editor for **Drakengard 3** saves (any
region: BLUS31197, NPUB31251, NPEB01407, BLJM61043) from **[dod3-recomp](https://github.com/soyjxck/dod3-recomp)** and **RPCS3**.
Native Windows program (Win32 + Direct3D 11 + Dear ImGui), the same stack and
look as the dod3-recomp launcher, with a Russian / English interface.

Небольшой открытый (MIT) редактор сохранений **Drakengard 3** для dod3-recomp
и RPCS3. Интерфейс на русском и английском, переключатель в правом верхнем углу.

> Fan-made and unofficial. Not affiliated with Square Enix or the dod3-recomp
> project. The program contains no game assets. **Keep a copy of your saves.**

<p align="center">
  <img src="assets/screenshot-1-en.png" width="48%">
  <img src="assets/screenshot-2-en.png" width="48%">
  <img src="assets/screenshot-3-en.png" width="48%">
  <img src="assets/screenshot-4-en.png" width="48%">
</p>

## Using it · Как пользоваться

1. Close the game. · Закройте игру.
2. Run `dod3-save-editor.exe` (one file, no installer, no extra DLLs).
3. Drop the save's `PAYLOAD` onto the window, or press **Open PAYLOAD…** (Ctrl+O).
   Перетащите `PAYLOAD` из папки сейва в окно или нажмите **Открыть PAYLOAD…**.
   The file can also be dropped onto the .exe itself.
4. Edit, then **Save** (Ctrl+S). With **Back up to .bak** on (default), the
   previous file is kept next to it as `PAYLOAD.bak`.
   Сохраните (Ctrl+S); прежняя версия останется рядом как `PAYLOAD.bak`.

Where the save is · Где лежит сейв:

```
dod3-recomp: <folder with dod3.exe>\gamedata\dev_hdd0\home\00000001\savedata\NPUB31251-SAVE\PAYLOAD
RPCS3:       <folder with rpcs3.exe>\dev_hdd0\home\00000001\savedata\<ID>-SAVE\PAYLOAD
             <ID>: BLUS31197, NPUB31251, NPEB01407, BLJM61043
```

The PAYLOAD format is the same in every region, so a save edited here can be
moved between these folders.

A save folder holds `PARAM.SFO`, `PARAM.PFD` and `PAYLOAD`. Only `PAYLOAD` is
edited. dod3-recomp and RPCS3 keep it **unencrypted** (their `PARAM.PFD` is an
8-byte stub), so nothing has to be re-signed. A `PAYLOAD` copied from a real PS3
is encrypted: the editor says so and refuses it; decrypt it first with Apollo
Save Tool / Bruteforce Save Data, and re-sign it before putting it back on a PS3.

### What it edits · Что редактируется

| Tab | Fields |
|---|---|
| **Resources / Ресурсы** | Carried gold (+100 000, Max 999 999 999), total gold earned, Zero's experience (Max), the 5 weapon-upgrade materials (presets 50 / 99 / 999, Max all) |
| **Progress & unlocks / Прогресс и анлоки** | Counters for missions, Accord's requests and weapons per kind; one-click unlocks for all missions, all Accord's requests, all swords / spears / combat bracers / chakrams; a view of each weapon table (id, level, DLC) |
| **File info / О файле** | Path, size, header, encryption check, PARAM.PFD kind, backup, list of changed offsets (old → new), the offset map |

Unlocks are **non-destructive**: entries that already hold a value (a mission's
rank, a weapon's level, a DLC weapon) are never overwritten; only missing ones
are added.

### Look and feel · Оформление (1.3.2)

- **Accent colour / Цвет акцента.** 
  By default the accent follows the Windows
  accent colour and updates live when it changes. 
  The round button left of
  RU / EN opens a hue wheel with presets (System, the original crimson, azure,
  emerald, amethyst, amber, rose, teal). 
  Only accents change (buttons,
  highlights, the drop-zone border and glow, checkmarks, the logo); the dark
  background stays. 
  Very pale or very dark picks are clamped so text stays
  readable. 
  The selection is saved in the `settings.ini` file, located at
  `%APPDATA%\dod3-save-editor\settings.ini`.
  
  По умолчанию цвет выделения соответствует
  цвету выделения в Windows и обновляется в режиме реального времени при его изменении.
  Круглая кнопка слева от
  RU / EN открывает колесо оттенков с предустановками («Система», исходный малиновый, лазурный,
  изумрудный, аметистовый, янтарный, розовый, бирюзовый).
  Меняются только акценты (кнопки,
  подсветка, граница и свечение зоны перетаскивания, галочки, логотип); тёмный
  фон остаётся неизменным.
  Очень бледные или очень тёмные оттенки ограничиваются, чтобы текст оставался
  читаемым.
  Настройки сохраняются в файле `settings.ini`, расположенном по адресу
  `%APPDATA%\dod3-save-editor\settings.ini`.
  
- **Two corner companions / Два спутника в углах.**
  Bloom sits on the left, Zero on the right. You can interact with them.
  Each can be turned off under the accent popup (Companions).

  В углах сидят два спутника, Bloom слева и Zero справа. С ними можно
  взаимодействовать. Каждого можно выключить в окне акцента (Спутники).

- **Something on the drop screen / Кое-что на экране загрузки.**
  Linger over the empty drop zone. The English tooltip follows the UI language
  (and has a Russian translation).

  Задержитесь над пустой зоной перетаскивания. Подсказка следует языку
  интерфейса.

- **Letters in the background / Буквы на фоне.**
  After a PAYLOAD is open, faint Celestial Alphabet letters drift behind the
  panels. Shake the cursor and they may have something to say.

  Когда PAYLOAD открыт, за панелями плывут бледные буквы небесного алфавита.
  Тряхните курсор, и у них может найтись что сказать.

## Save format (decrypted `PAYLOAD`)

49 152 (0xC000) bytes, every value a big-endian `u32`. Offsets from the public
[Apollo Save Tool patches](https://github.com/bucanero/apollo-patches/blob/main/PS3/NPJB00380.savepatch)
(savedata.jp), checked byte by byte against a real dod3-recomp save:

| Offset | Field | Reference save | Editor |
|---|---|---|---|
| `0x0000` | Header, always `0x00000006`; `0x04`–`0x43` are `0xFF` padding | 6 | check |
| `0x004C` | Carried gold | 52 507 | edit |
| `0x0050` | Zero's level (inferred: matches the in-game level, not in Apollo) | 60 | read-only |
| `0x0054` | Zero's experience | 1 106 100 | edit |
| `0x0058`–`0x0064` | 4 × u32, one per weapon kind; values fall inside each kind's id range — most likely the **equipped weapon id** per kind (inferred) | 9, 9, 10, 8 | read-only |
| `0x02AC`–`0x02BC` | 5 weapon-upgrade materials | 95, 37, 29, 24, 26 | edit, 0–999 |
| `0x02C4` | Mission progress value (Apollo's "All Mission Clear" sets 47) | 47 | unlock |
| `0x02CC` | 48 mission entries; 0 = not cleared, else 1/2/3/4 (rank or branch state) | all 48 set | unlock |
| `0x04D0` | 72 Accord's request entries; 0 = not done, else 1/2/4 | 37 of 72 | unlock |
| `0x08C8` | Swords: 64 slots × 12 bytes | 22 owned (ids 0–21) | unlock |
| `0x0BC8` | Spears | 13 owned (ids 0–12) | unlock |
| `0x0EC8` | Combat bracers | 11 owned (ids 0–10) | unlock |
| `0x11C8` | Chakrams | 11 owned (ids 0–10) | unlock |
| `0x2294` | Total gold earned | 600 000 | edit |

**Weapon slot** (12 bytes): `u32 id`, `u32 level` (0-based, 0–3 = Lv1–Lv4),
`u32 flags` (0 or 2; Apollo writes 2 for a newly given weapon). An empty slot is
`FFFFFFFF 00000000 00000000`. The game keeps owned weapons packed at the start
of the table in id order. Apollo's "all weapons" patches cover ids 0–17 (swords),
0–11 (spears), 0–10 (bracers) and 0–9 (chakrams); higher ids, as in the
reference save, are DLC weapons. The editor fills only missing base-game ids
(level 0, flags 2), keeps every existing slot as it is and keeps the id order.

There is no checksum inside `PAYLOAD`; on a PS3 only `PARAM.PFD` signs it.

## Building · Сборка

Cross-compiling from Linux (what the release is built with):

```sh
sudo apt install mingw-w64 g++ cmake make
make            # -> bin/dod3-save-editor.exe (static: no libstdc++/libgcc/winpthread DLLs)
make test       # save-format tests + headless UI smoke test, native
make package    # packages/dod3-save-editor-win64.zip and -src.zip
```

With CMake (Windows with MSVC or MinGW, or cross):

```sh
cmake -B obj -DCMAKE_TOOLCHAIN_FILE=tools/mingw-w64.cmake && cmake --build obj   # cross
cmake -B obj && cmake --build obj --config Release                                # on Windows
```

The tests run against a real save when one is at `tests/data/PAYLOAD` (not
shipped: it is someone's save) and always run the synthetic checks:
`./bin/test_save_format path/to/PAYLOAD` also works.

The program imports only system DLLs: `KERNEL32`, `USER32`, `GDI32`, `SHELL32`,
`COMDLG32`, `dwmapi`, `d3d11`, `D3DCOMPILER_47` and `msvcrt`.

## Layout · Структура

```
src/save_format.{h,cpp}   the PAYLOAD format: load/validate/save (+.bak), fields, unlocks. Pure C++17.
src/ui_theme.{h,cpp}      palette, Inter fonts, drawn widgets and the Zero-flower motif (ImDrawList only)
src/ui_editor.{h,cpp}     the editor as an ImGui panel; platform hooks via EditorHost
src/settings.{h,cpp}      settings.ini: language, accent, backups, companion toggles
src/celestial.{h,cpp}     Celestial Alphabet letters, drawn as vectors
src/mascot.{h,cpp}        Bloom and Zero, the corner companions
src/recovery.{h,cpp}      recovery file for unsaved edits. Pure C++17.
assets/mascot/            sprite atlases cut by tools/cut_sprites.py from the sheets in design/
src/main_win32.cpp        Win32 window, D3D11, dark title bar, DPI, dialogs, drag and drop, system accent, links
assets/                   icon (drawn by tools/make_icon.py), manifest, resources
tools/embed_fonts.cmake   Inter TTF -> C arrays (as dod3-recomp does); embed_mascot.cmake does the same for the sprites
third_party/imgui         Dear ImGui 1.92.9b (core, win32 + dx11 backends), as in dod3-recomp
third_party/fonts/inter   Inter 4.1 (Latin + Cyrillic), SIL OFL 1.1
third_party/stb           stb_image v2.34 (public domain / MIT), used to load the companion sprites
tests/                    test_save_format.cpp (format), test_lang.cpp (language mapping), ui_smoke.cpp (headless UI run, fails on any ImGui assert)
```

### Using it inside dod3-recomp

`save_format.*` has no dependencies and can be compiled into the launcher as
is. The panel is platform-free too: create a `dod3ui::SaveEditor` with an
`EditorHost` that supplies the open/save dialogs, call `theme::load_fonts()` /
`theme::apply_style()` (or map the palette to the launcher's `look`), and call
`draw_panel()` inside a page or tab. Both projects use Dear ImGui 1.92.9b and
Inter.

## Legal

This project is not affiliated with or endorsed by Square Enix. Drakengard 3,
its characters and all of its assets belong to their owners. None of the game's
assets are included.

The code in this repository is under the [MIT License](LICENSE). It includes
[Dear ImGui](https://github.com/ocornut/imgui) (MIT), the
[Inter](https://github.com/rsms/inter) typeface (SIL Open Font License 1.1)
and [stb_image](https://github.com/nothings/stb) (public domain / MIT).
`THIRD_PARTY_LICENSES.txt` in the release archive lists these in full.

Этот проект не связан со Square Enix и не одобрен ею. Drakengard 3, её
персонажи и все ассеты принадлежат своим владельцам. Ассетов игры в проекте нет.

Код в этом репозитории под [лицензией MIT](LICENSE). В него входят
[Dear ImGui](https://github.com/ocornut/imgui) (MIT), шрифт
[Inter](https://github.com/rsms/inter) (SIL Open Font License 1.1) и
[stb_image](https://github.com/nothings/stb) (public domain / MIT).
Полные тексты лицензий лежат в `THIRD_PARTY_LICENSES.txt` в архиве релиза.

## Credits · Авторы

- Made by FaaSNER (ASODEX Project) with Минара (Grok). · Авторы: FaaSNER (ASODEX Project) и Минара (Grok).
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut: the user interface. · интерфейс.
- [Inter](https://github.com/rsms/inter) by Rasmus Andersson: the typeface. · шрифт.
- [stb_image](https://github.com/nothings/stb) by Sean Barrett: loading the companion sprites. · загрузка спрайтов спутников.
- The Zero mascot art is fan art by FaaSNER. The Bloom sprites were made by FaaSNER with AI tools for this project.
  Арт Zero: фан-арт FaaSNER. Спрайты Bloom сделаны FaaSNER с помощью ИИ специально для проекта.
