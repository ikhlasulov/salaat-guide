# Инструкция для ИИ-агентов

Тулчейн и скрипты сборки лежат в соседнем каталоге **`../dev-garage`**
(полный путь: `/var/home/ikhlasulov/Userland/Текст/Проекты/Программирование/dev-garage`).
Не ищите компилятор и Wine в `/tmp/opencode`.

- MinGW-w64, make, Xvfb, xdotool, ffmpeg, zip — в toolbox-контейнере `salaat-dev`;
  скрипты гаража сами перезапускаются в нём.
- Portable Wine — `../dev-garage/wine/bin/wine`.
- Inno Setup 5.5.9 (`ISCC.exe`) — в общем префиксе
  `../dev-garage/wineprefix/drive_c/Inno/ISCC.exe`.
- Инструкция: `../dev-garage/README.md`.

Основные команды:

```bash
../dev-garage/scripts/build.sh .
../dev-garage/scripts/test.sh .
../dev-garage/scripts/smoke.sh .
../dev-garage/scripts/installer.sh .
../dev-garage/scripts/zip.sh .
../dev-garage/scripts/make-release.sh .
../dev-garage/scripts/gui.sh .
```

Проект: **salaat-guide** — нативное Win32-приложение «Salaat Guide»
(пошаговое обучение намазу) для Windows XP SP3 и новее. Содержимое перенесено
из раздела «Намаз» проекта Islamic Library (`../islamic-library`) и данных
Maktaba (`../maktaba`).

- Данные уже лежат в `data/` (JSON и PNG); при необходимости их можно
  переимпортировать: `python3 tools/import_data.py` (нужен Pillow только для
  `tools/make_icon.py`; `pack_data.py` использует чистый Python).
- Иллюстрации поз (`data/images/education/*.png`) — оригинальные ассеты
  inNamaz из XAPK `inNamaz+-+обучение+намазу_13.0.0_APKPure.xapk`
  (`assets/flutter_assets/assets/education/`): takbir, qiyom, ruku, sajda,
  jalsa, salam, straight, dua. Не перерисовывать и не заменять.
- Арабские оригиналы с огласовками — `data/arabic.json` (источники указаны
  в самом файле: quran.com API imlaei, sunnah.com/…, Hisn al-Muslim).
  Если транслитерация расходится с эталонным арабским, правится транслитерация.
- В шагах молитвы текст не прокручивается: `applyFittedDocument` в
  `src/render.cpp` уменьшает кегль до вписывания, полоса прокрутки скрыта.
- Слои «арабский» и «транслитерация» переключаются в меню `Вид` (хотя бы
  один всегда включён), настройки — `show_arabic`, `show_transliteration`.
  Пояснения к шагам скрываются пунктом `Вид → Показывать пояснения`
  (`show_explanations`, по умолчанию включены).
- `tools/pack_data.py` собирает `build/gen/*` (zlib-ресурсы и `data.rc`).
- Ядро: `src/guide.*` (данные, разрешение шагов), `src/render.*` (документы
  RichEdit), `src/images.*` (масштабирование и альфа-композиция иллюстраций),
  `src/settings.*`, `src/json.*`, `src/util.*`.
- UI: `src/mainwindow.*`, `src/dialogs.*`, `src/app.rc`, `src/resource.h`.
- Тесты: `tests/test_guide.cpp` → `build/test_guide.exe`; ожидается
  `6785 passed, 0 failed`.
- Smoke-тест `test-wine.sh` пишет скриншоты в `tests/out/` (вне git).
- Правила интерфейса — в `IMPORTANT.md`: структура «меню → дерево
  содержания слева + серая рабочая область справа», без тулбара, статусбара
  и белой панели; только стандартные контролы Win32, системные
  цвета/шрифты, без кастомной отрисовки; иллюстрации — контентные картинки в
  стандартных `STATIC`/`ImageList`.
- Иконка приложения: `src/assets/app-icon.png` → `src/assets/app.ico`
  (`python3 tools/make_icon.py`, нужен Pillow на хосте).


## Интерфейс (после редизайна)

Полные правила — в `IMPORTANT.md`. Кратко:

- Структура: меню → дерево содержания слева + серая рабочая область справа
  (`COLOR_BTNFACE`); верхнего/нижнего тулбара и статусбара нет, белой
  страницы `m_pagePanel` нет.
- Дерево: только разделы — `Намаз` + шесть молитв, `Омовение (вуду)`,
  `Позы намаза`, `О намазе` + шесть статей, `Формулы`, `Короткие суры`.
  Узлов шагов в дереве нет; шаги — страницы проигрывателя с «Назад / Далее»
  внизу и прогрессбаром.
- Обзор: `SysListView32` (Намаз / Ракааты right / Время), внизу read-only
  RichEdit описания и кнопка «Открыть урок». Позы: галерея значков + белая
  сцена + описание на сером фоне. Статьи/формулы/суры: полужирный заголовок,
  подзаголовок, RichEdit.
- Только `lfMessageFont` и `FW_BOLD`; `m_titleFont` (4/3) удалён.
  `applyFittedDocument` и контент RichEdit не менять.
- Запрещены `m_bar*`, `m_status`, `m_pagePanel`, `m_titleFont`, `RGB()`,
  кастомная отрисовка; иллюстрации — только контентные PNG.
- Smoke-тест (`test-wine.sh`) запускает Wine с No Theme (winecfg → Desktop
  Integration → No Theme).

## Общая база

Модули `json`, `atomic_file`, `text_util` (и `search_text` в quran/isnad)
лежат в `third_party/win32-common/src` и синхронизируются из соседнего
репозитория `../win32-common` командой `python3 ../win32-common/tools/sync_common.py`.
Не редактируйте копии внутри `third_party/win32-common` вручную.
Версия приложения берётся из `VERSION`; `tools/gen_version.py` генерирует
`build/gen/version.h`, `version.rc`, `version.iss` и манифест.
