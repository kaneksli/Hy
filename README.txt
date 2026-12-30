CS2 External ESP — версия без драйвера, сборка через GitHub Actions

Файлы:
  esp.cpp                       — внешний ридер (ReadProcessMemory) + GDI layered-оверлей,
                                  без инъекции, без драйвера, без консоли.
  .github/workflows/build.yml   — сборка cs2_esp.exe на windows-latest (MSVC x64).

Как собрать без установки Visual Studio на свой ПК:
  1. Создать репозиторий на GitHub (приватный тоже подойдёт).
  2. Загрузить в корень репозитория: esp.cpp и папку .github/workflows/build.yml.
     Через веб-интерфейс GitHub: "Add file -> Upload files" можно перетащить оба.
  3. Открыть вкладку "Actions" -> "Build CS2 ESP" -> "Run workflow" -> "Run workflow".
  4. Через ~30-60 секунд в этом run появится артефакт cs2_esp.exe — скачать zip и достать .exe.

Запуск:
  CS2 с ботами и -insecure (Steam -> Параметры запуска) -> cs2_esp.exe. Выход: End.
  При первом запуске SmartScreen может ругаться на неподписанный .exe:
  "Подробнее" -> "Выполнить в любом случае". К VAC это отношения не имеет.

Оффсеты: github.com/webaibtw/cs2-dumper (30.12.2026).
dwEntityList=0x2714590, dwViewMatrix=0x25643D0, dwLocalPlayerPawn=0x255EAB8.
VOLATILE — после патча игры обновить константы в namespace off и перезапустить workflow.
