# RC-ONE · RES-01/02 · AC-06, AC-20

[План](../plan.md) 81958AFC · RC-03, 06, 08–10, 26–31. Сверка файлов до объединения, SHA-256. Игру, импорт, сборку и автотесты не запускал. Личные слоты и журналы исключены.

## Откуда брать файлы

[База куратора](../curator/base.json) совпала с Game по 542 рабочим файлам. У [«Цербера 7»](../../night/RESULT.md#L3) и Night совпадают 577 из 578 файлов, включая оба EXE 7E6A14F2 и B7904A63. Различается README.txt с указаниями к пробе. Ни его, ни старые EXE в выпуск не включать. В [Street](../../street/source-4.json) A1DE2A61 и [ZFix3](../../zfix/source-3.json) 6D887E29 сверено по 81 из 81 SHA. Это неполные деревья. Поверх Night достаточно ZFix3, в нём сохранён Street, отличаются только animation.h, combat.h, entry.h, game.h, grip.h, practice_motion.h.

| До объединения | Разница с Game | Состав |
|---|---|---|
| src | +14, замен 25 | 73 файла |
| tools | +3, замена effects.py | 39 файлов |
| data | +24, замен 0 | 408 файлов, включая 227 pack, 212 файлов f2, 91 WAV и 6 MP4 |
| codecs | совпадают | DLL, COPYING, README.md |

Для повторной сверки неизменяемых данных SHA-256 от строк `<sha256 нижним регистром>  <путь от корня с />\n`, сортировка по пути с учётом регистра, UTF-8. Для data получено `0f1e4c6c5a1c566ad7ad9fad94468c8f863aa415ce7c90420dbdeff6a30e2728`, для codecs `7c700d70735d9fce07de4c37c43f87c4b15a814d92cefcaa8847bacc182aa87c`.

## Что теряет старый импорт

- [Микшер](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/audio.h#L92) открывает street-3…5, [затем](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/audio.h#L121) cerberus-0…11 и cerberus-alt-3, -11 даже без посещения этих сцен. Все 91 WAV непустые, стерео PCM 16 бит, 44100 Гц. Для 15 новых совпали длина и пик из fx/{street,cerberus}.tsv. [effects.py](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/tools/effects.py#L41) при обычном запуске создаёт уличные, для 12 основных псов нужен отдельный --cerberus. Обе альтернативы отсутствуют в импорте. Их копии в [followup/curator](../../followup/curator/sounds.tsv) совпали по SHA CF0D78D6 и 0CE02DA4.
- В [build.cmd](../../../../../../.local/jill-b10-builds/cerberus/Night/build.cmd#L4) отсутствуют вызовы tools/cerberus_actors.py, cerberus_fx.py и cerberus_drops.py. Нужны [actors](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/renderer.h#L319) и [fx, drops](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/smoke.h#L41) с префиксом cerberus- и расширением .pack. [cerberus-up.tsv, cerberus-down.tsv](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/cerberus_climb.h#L14) совпали с [авторскими](../../pack/animator/README.md#L16) up.tsv, down.tsv, соответственно 64 и 56 последовательных ключей по 61 числу.
- Сохранить готовые данные, проверять комплект отдельно от компиляции. При полном импорте нужны и четыре файла из двух пунктов выше, для которых нет генератора в tools. [opening.cmd](../../../../../../.local/jill-b10-builds/cerberus/Night/tools/opening.cmd#L6) оставляет tools/pictures.exe, который нужен только [импортёру](../../../../../../.local/jill-b10-builds/cerberus/Night/tools/opening.py#L24). Проверить один EXE рекурсивно, в том числе после импорта.

## Границы проверки

[Меню](../../../../../../.local/jill-b10-builds/cerberus/Night/launcher/main.cpp#L243) и [команды игры](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/main.cpp#L131) используют каталог EXE для данных и saves. --out переопределяет вывод диагностики, путь saves остаётся прежним. Для --check нужен также отдельный рабочий каталог. В старых скриптах City.exe упоминают все 11 tests/**/*.py и build-game.cmd. Проверить обе ветки и старый слот в изолированной копии. [Загрузчик](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/world.h#L264) допускает прежний размер без themeStream, проверка меню сама по себе загрузку не подтверждает.

[HD](../../../../../../.local/jill-b10-builds/cerberus/ZFix3/src/hd.h#L19) использует локальный libwebpdecoder-3.dll AAA6B826 и опциональные Packs, hd.tsv. Релиз без пользовательских пакетов. В неизменённом views.json 309 видов с HD, 293 RE3 и 16 RE2. profiles.json идентичен work/hd-packs/profiles.json. [Контроль](../../../../../../.local/jill-b10-builds/cerberus/Night/tests/v3/windows.py#L36) требует tests/webp-check, SHA тестового фона и маски совпали с таблицей. Проверить замену и возврат базового вида при снятой маске отдельно от обычного запуска. Совместимость с внешними модами здесь не проверялась.
