# CMU Graphics Lab Motion Capture Database

Клипы из `tools/mocap/cmu_selection.csv` взяты из базы CMU Graphics Lab Motion Capture
Database (mocap.cs.cmu.edu), в BVH-конвертации Bruce Hahne (cgspeed.com, выпуск 2010). Копия
лежит на GitHub: `una-dinosauria/cmu-mocap`, коммит `09a07f54f3bbb58797325f009282d0b2048a2871`.
Скачать заново: `tools/mocap/fetch_cmu.sh`. Файлы проверяются по SHA-256.

## Условия использования (из `READMEFIRST.txt` этой конвертации)

> CMU places no restrictions on the use of the original dataset, and I (Bruce) place no
> additional restrictions on the use of this particular BVH conversion.
>
> Use this data! This data is free for use in research and commercial projects worldwide.
> If you publish results obtained using this data, we would appreciate it if you would send
> the citation to your published paper to jkh+mocap@cs.cmu.edu, and also would add this text
> to your acknowledgments section: "The data used in this project was obtained from
> mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217."

## Текст для титров и экрана «Об игре»

The data used in this project was obtained from mocap.cs.cmu.edu.
The database was created with funding from NSF EIA-0196217.

## Что в наборе

Клипы по категориям (2027.57 добавила записи ходьбы, бега и жестов для `film_scenes.py`,
2027.57.1 — 104_04, 104_37, 104_56, 33_02, 79_69: бег с ускорением и остановкой, прыжок, жесты радости;
2027.57.2 — 07_xx, 16_xx, 91_xx, 104_57, 132_01, 77_02: походка, остановка, раскрытые руки; 13_26, 13_27, 14_25, 14_26,
34_02, 49_03, 143_25: движения болельщиков, `tools/crowd/fan_motion.py`):

| Категория | Клипы | Что там |
|---|---|---|
| `run` (37) | 127_03–127_29, 35_17–35_23, 16_xx, 02_03 | бег, переход шага в бег, резкая остановка, бег по дуге, повороты на 90° на бегу, «стоп — бег», рывок в сторону |
| `kick` (10) | **10_01–10_06, 11_01** — удар по футбольному мячу; 74_03–74_06 — удары ногой из единоборств | замах, удар, проводка |
| `side_back` (11) | 83_xx, 69_39–41, 76_11, 09_12 | приставные шаги, ходьба спиной, разворот на месте |
| `jump` (16) | 118_01–05, 91_39–41, 124_05, 124_11, 127_21–28 | прыжки: основа для удара головой и выпрыгивания вратаря |
| `fall` (6) | 90_16, 90_18, 85_15, 22_12, 23_12, 91_59 | падение лицом, подсечка, спотыкание |
| `get_up` (12) | 139_16–18, 140_01–04, 140_08–09, 111_06–08 | подъём с газона: с живота, со спины, с боку |
| `catch` (2) | 33_01, 34_01 | бросок и ловля (мяч для американского футбола): основа для рук вратаря |
| `walk`, `stand` (7) | 07_01, 08_04, 17_02, 35_01, 39_01, 82_10, 14_24 | ходьба: обычная, медленная, злая, грустная; жесты стоя |

Чего в CMU нет: вратарских нырков, ударов головой, финтов, празднований, борьбы плечом.
Их нужно брать из Mixamo или снимать самим (см. `README.md`).
