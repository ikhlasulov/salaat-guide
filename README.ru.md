<p align="center">
  <img src="README/logo.png" alt="Salaat Guide" width="160"/>
</p>

<h1 align="center">Salaat Guide</h1>

<p align="center">
  Пошаговое руководство по намазу для Windows XP SP3 и новее.<br>
  Нативный Win32 / Common Controls v6 · C++17 · 32-бит · статическая сборка.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="Лицензия: GPL v3"/></a>
  <a href="https://www.windows.com/"><img src="https://img.shields.io/badge/Windows-XP%2B-0078D6?logo=windows&amp;logoColor=white" alt="Windows XP+"/></a>
  <a href="https://en.cppreference.com/w/cpp/17"><img src="https://img.shields.io/badge/C%2B%2B-17-00599C?logo=c%2B%2B&amp;logoColor=white" alt="C++17"/></a>
  <a href="https://learn.microsoft.com/windows/win32/api/_winmsg/"><img src="https://img.shields.io/badge/UI-Win32%20%2F%20Common%20Controls-6E6E6E" alt="Win32"/></a>
  <a href="https://github.com/ikhlasulov/salaat-guide/releases"><img src="https://img.shields.io/github/v/release/ikhlasulov/salaat-guide?label=release" alt="Последний релиз"/></a>
</p>

<p align="center">
  <a href="README.md">English</a> · <a href="README.ru.md">Русский</a>
</p>

## Обзор

**Salaat Guide** — бесплатное нативное приложение для Windows, которое
пошагово учит совершению намаза. Готовый материал из раздела «Намаз» проекта
Islamic Library перенесён на Win32 как отдельная полностью офлайн-программа:
шесть намазов с пошаговыми уроками и иллюстрациями, малое омовение (вуду,
тахарат), галерея поз намаза, шесть статей о намазе, произносимые формулы и
короткие суры.

Все тексты и иллюстрации вшиты в исполняемый файл как сжатые ресурсы; файлы
данных, интернет, аккаунт и телеметрия не нужны. Интерфейс построен только на
стандартных системных элементах эпохи Windows XP–11 и следует системной теме,
цветам и шрифтам.

<p align="center">
  <img src="README/main.png" alt="Salaat Guide — намазы" width="900"/>
</p>

## Возможности

- **Шесть намазов по шагам** — Фаджр (17 шагов), Зухр (30), Аср (30), Магриб
  (24), Иша (30) и Витр (25) с указанием ракаатов, текстами чтения,
  пояснениями и иллюстрациями (одна картинка, две рядом и две друг под
  другом).
- **Омовение (вуду, тахарат)** — все девять шагов от намерения до мытья ног,
  с иллюстрациями и полосой прогресса.
- **Позы намаза** — галерея из девяти поз с миниатюрами, большой
  иллюстрацией и описанием выбранной позы.
- **Всё о намазе** — шесть статей (что такое намаз, кто обязан, условия,
  этикет, что нарушает намаз, намаз с телефона) с заголовками, списками,
  цитатами и вложенными разделами, оформленными в RichEdit.
- **Формулы и короткие суры** — 19 произносимых формул (такбир, сана,
  ташаххуд, салават, дуа) и четыре короткие суры в транслитерации.
- **Удобная навигация** — `←` / `→` переключают шаги, `Enter` начинает урок
  или переходит к следующему шагу, `Esc` возвращает к списку намазов,
  `Ctrl+1`…`Ctrl+6` переключают разделы; последняя позиция и размер окна
  восстанавливаются при следующем запуске (можно отключить в
  `Вид → Открывать последнее место`).
- **Нативный интерфейс**: меню, текстовые кнопки, `SysTabControl32`,
  `SysListView32`, RichEdit, полоса прогресса, строка состояния и диалог из
  ресурсов. Используются системные цвета, системный шрифт и системная тема,
  без собственной отрисовки, owner-draw контролов и HTML/WebView-движка.
  Единственные значки — значок приложения и содержательные иллюстрации
  руководства.
- **Офлайн и приватность**: все тексты и иллюстрации находятся в
  исполняемом файле; приложение не обращается к сети и не собирает данные.

## Скриншоты

| Пошаговый урок | Две иллюстрации (Такбир) |
|---|---|
| ![Шаг](README/step.png) | ![Такбир](README/takbir.png) |

| Иллюстрации друг под другом (Джалса) | Омовение (вуду) |
|---|---|
| ![Джалса](README/jalsa.png) | ![Омовение](README/wudu.png) |

| Позы намаза | Всё о намазе |
|---|---|
| ![Позы](README/positions.png) | ![О намазе](README/about.png) |

| Формулы | Короткие суры |
|---|---|
| ![Формулы](README/formulas.png) | ![Суры](README/surahs.png) |

<p align="center">
  <img src="README/finish.png" alt="Урок завершён" width="440"/>
  <img src="README/about-dialog.png" alt="О программе" width="440"/>
</p>

## Запуск

### Установщик

Скачайте `SalaatGuide-1.0.0-setup.exe` со страницы
[Releases](https://github.com/ikhlasulov/salaat-guide/releases) и запустите.
Стандартный мастер установит приложение для всех пользователей:

- на 64-битной Windows — в `C:\Program Files (x86)\Salaat Guide`;
- на 32-битной Windows — в `C:\Program Files\Salaat Guide`.

Создаётся ярлык в меню «Пуск»; ярлык на рабочем столе — по желанию. В папке
установки находятся `SalaatGuide.exe`, `LICENSE`, `THIRD_PARTY.md` и
стандартный деинсталлятор (`unins000.exe` / `unins000.dat`).

### Portable-архив

Скачайте `SalaatGuide-1.0.0-win32.zip` со страницы
[Releases](https://github.com/ikhlasulov/salaat-guide/releases), распакуйте в
любую папку и запустите `SalaatGuide.exe`:

```text
SalaatGuide-1.0.0-win32\
  SalaatGuide.exe
  LICENSE
  THIRD_PARTY.md
```

Исполняемый файл статически слинкован с runtime MinGW и не требует
дополнительных библиотек на Windows XP и новее (32- и 64-битной Windows).

Настройки хранятся в `%APPDATA%\SalaatGuide\settings.json`. Переменная
окружения `SALAAT_GUIDE_DATA_DIR` переопределяет папку для portable-режима и
тестов.

## Горячие клавиши

| Клавиша | Действие |
|---|---|
| `←` / `→` | Предыдущий / следующий шаг в уроке намаза или омовения |
| `Enter` | Начать выбранный намаз; следующий шаг / завершить / готово в проигрывателе шагов; открыть намаз в списке |
| `Esc` | Вернуться к списку намазов из урока |
| `F1` | О программе |
| `Ctrl+1` … `Ctrl+6` | Переключить раздел: Намаз, Омовение, Позы намаза, О намазе, Формулы, Короткие суры |
| `Tab` / `Shift+Tab` | Перемещение фокуса между элементами |
| Двойной клик | Открыть урок выбранного намаза |

## Сборка из исходников

Требования: MinGW-w64 (`i686-w64-mingw32-g++`, `i686-w64-mingw32-gcc`,
`i686-w64-mingw32-windres`), GNU Make и Python 3 (только стандартная
библиотека) для упаковки ресурсов. Данные уже лежат в `data/`.

```bash
git clone https://github.com/ikhlasulov/salaat-guide.git
cd salaat-guide
./build.sh
```

`build.sh` собирает:

```text
dist/SalaatGuide.exe    — 32-битное GUI-приложение
build/test_guide.exe    — консольный прогон тестов ядра
```

Установщик собирается Inno Setup 5.5.9 Unicode (совместим с Windows XP+) из
`installer/SalaatGuide.iss`:

```text
ISCC.exe installer\SalaatGuide.iss
```

Получается `dist/SalaatGuide-1.0.0-setup.exe`.

## Тестирование

```bash
make test
(cd build && wine test_guide.exe)
./test-wine.sh
```

Ожидаемый результат: `5276 passed, 0 failed`. `./test-wine.sh` запускает те
же тесты под Wine и открывает приложение в Wine/Xvfb, сохраняя скриншоты в
`tests/out/` (`app.png`, `step.png`, `step2.png`, `jalsa.png`, `wudu.png`,
`positions.png`, `about.png`, `formulas.png`, `surahs.png`, `finish.png`,
`about_dialog.png`).

## Данные

- `%APPDATA%\SalaatGuide\settings.json` — положение и размер окна, активный
  раздел, последний намаз и шаг, последний шаг омовения и параметр
  «Открывать последнее место».
- `SALAAT_GUIDE_DATA_DIR` — необязательное переопределение каталога для
  portable-режима и тестов.
- Файлы записываются атомарно: временный файл, `FlushFileBuffers`, затем
  `MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`.

Тексты и иллюстрации руководства вшиты в исполняемый файл как
zlib-сжатые `RCDATA`-ресурсы; приложение их никогда не изменяет.

В `data/` лежат импортированные исходные материалы в читаемом виде (JSON и
PNG). Их можно заново получить из соседних проектов командой
`python3 tools/import_data.py` и упаковать командой
`python3 tools/pack_data.py`.

## Структура проекта

```text
src/
  main.cpp           точка входа, single-instance mutex, акселераторы
  mainwindow.*       главное окно Win32, вкладки, проигрыватели шагов, списки
  dialogs.*          диалоги из ресурсов («О программе»)
  render.*           сборка документов RichEdit и форматирование
  guide.*            встроенные данные, разрешение шагов, иллюстрации
  images.*           масштабирование и альфа-композиция иллюстраций
  settings.*         settings.json
  json.*             минимальный JSON-парсер/сериализатор
  util.*             UTF-8/UTF-16, пути, атомарная запись файлов
  resource.h, app.rc, app.manifest, assets/
  third_party/miniz/ zlib-совместимый декомпрессор
data/                исходные JSON руководства и иллюстрации
build/gen/           сгенерированные id ресурсов и сжатые ресурсы
tests/               test_guide.cpp
installer/           скрипт Inno Setup для установщика Windows
README/              логотип и скриншоты интерфейса
tools/               import_data.py, pack_data.py, make_icon.py
```

## Благодарности

- **Содержимое и иллюстрации руководства**: готовый раздел «Намаз» проекта
  Islamic Library (намазы, шаблоны шагов, цитаты, суры, тахарат, позы и
  статьи). Названия формул взяты из Maktaba. Тексты и иллюстрации
  принадлежат их авторам и правообладателям.
- **Сжатие**: [miniz](https://github.com/richgel999/miniz) 3.0.2 (MIT).
- **Значок приложения**: рисунок Каабы из проекта Namaz
  (`src/assets/app-icon.png`), преобразованный в значок Windows без
  перерисовки.
- **Интерфейс**: системные элементы управления Windows, системные шрифты и
  системная тема.

Подробности — в [THIRD_PARTY.md](THIRD_PARTY.md).

## Лицензия

Copyright (C) 2026 Ikhlasulov.

Salaat Guide — свободное программное обеспечение: его можно распространять
и/или изменять на условиях **GNU General Public License, версии 3 или более
поздней**. Полный текст — в [LICENSE](LICENSE). Сторонние компоненты и данные
описаны в [THIRD_PARTY.md](THIRD_PARTY.md).

## Автор

**Ikhlasulov** — [github.com/ikhlasulov](https://github.com/ikhlasulov)

Сообщения об ошибках и предложения приветствуются.
