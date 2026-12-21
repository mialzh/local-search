# jdanoff search · KD-дерево и бенчмарки

Экспериментальная версия сравнивает точный поиск по 384-мерным эмбеддингам через KD-дерево с линейным перебором. Для пользователя остаются оба режима поиска, а запрос «По смыслу» проходит через векторный индекс с KD-деревом.

## Как устроен индекс

- При построении дерева выбирается координата с наибольшим разбросом. Точки делятся по медиане вдоль этой координаты.
- При запросе поиск сначала идёт в ближнее поддерево. Расстояние до разделяющей плоскости служит нижней границей для дальнего поддерева.
- Индекс объединяет соседние чанки по ID документа и расширяет выборку, если чанков пока недостаточно для точной выдачи с учётом равенств.

| Файл | Что в нём |
| --- | --- |
| [kd_tree.cpp](src/vector_search/kd_tree.cpp) | Построение дерева и обход ближайших точек |
| [vector_index.cpp](src/vector_search/vector_index.cpp) | Выдача по документам и эталонный линейный поиск |
| [vector_index_test.cpp](tests/unit/vector_index_test.cpp) | Проверки векторного индекса |

## Запуск

Запусти Docker и открой папку ветки в VS Code через **Dev Containers: Reopen in Container**. Запусти приложение в терминале контейнера.

```bash
bash run.sh
```

Веб-интерфейс доступен по адресу [localhost:8080](http://localhost:8080). Инструкция по окружению есть в [SETUP.md ветки main](https://github.com/mialzh/local-search/blob/main/SETUP.md).

## Результаты бенчмарков

Замерены два способа получить top-5 разных документов по одним и тем же 384-мерным векторам. В этом прогоне векторы синтетические и строятся из слов корпуса. Для каждой конфигурации использованы 12 запросов, 20 повторов и три отдельных прогона. В таблице приведены медианы трёх замеров, для поиска каждый замер представляет среднее время на запрос.

Окружение измерений — Linux x86-64, один логический CPU AMD EPYC 9V74, GCC 14.2 с `-O3 -DNDEBUG`. Строка с 12 документами — исходный набор. Остальные корпуса созданы встроенным генератором, который использует фрагменты этих документов. Количество символов в таблице задаёт минимальную длину документа.

| Документов | Мин. символов | Чанков | Построение KD, мс | KD, мкс/запрос | Перебор, мкс/запрос | KD / перебор |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 12 | — | 13 | 0,05 | 13,58 | 5,02 | 2,71× |
| 50 | 1 000 | 112 | 0,89 | 77,78 | 41,51 | 1,87× |
| 50 | 4 000 | 320 | 3,72 | 270,74 | 125,71 | 2,15× |
| 50 | 10 000 | 758 | 9,72 | 608,52 | 280,06 | 2,17× |
| 200 | 1 000 | 434 | 4,95 | 430,12 | 168,03 | 2,56× |
| 200 | 4 000 | 1 282 | 20,29 | 1 196,20 | 520,99 | 2,30× |
| 200 | 10 000 | 3 029 | 57,14 | 3 283,96 | 1 286,72 | 2,55× |
| 500 | 1 000 | 1 103 | 18,09 | 1 084,72 | 494,22 | 2,19× |
| 500 | 4 000 | 3 187 | 54,13 | 3 770,07 | 1 293,87 | 2,91× |
| 500 | 10 000 | 7 582 | 159,50 | 14 827,00 | 3 016,30 | 4,92× |

Во всех прогонах совпали ID документов, границы лучших чанков и расстояния. На этой выборке линейный поиск оказался быстрее во всех десяти конфигурациях. На самом большом корпусе поиск занял **14,83 мс через KD-дерево** и **3,02 мс через перебор**. Стенд обращается к индексу напрямую, а получение эмбеддингов происходит до начала замера.

## Как запустить бенчмарки

### Сборка стенда

В терминале Dev Container из корня ветки собери векторный стенд через CMake.

```bash
cmake -S . -B build-benchmark -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SERVER=OFF -DBUILD_TESTING=OFF
cmake --build build-benchmark --target vector_indexes_benchmark --parallel 2
benchmark=build-benchmark/tests/benchmark/vector_indexes_benchmark
```

Векторный стенд на Linux также можно собрать напрямую компилятором C++20. Для таблицы выше использовалась эта команда с GCC.

```bash
mkdir -p build-benchmark
benchmark=build-benchmark/vector_indexes_benchmark
c++ -std=c++20 -O3 -DNDEBUG -Isrc \
  tests/benchmark/vector_indexes.cpp src/vector_search/vector_index.cpp \
  src/vector_search/kd_tree.cpp -o "$benchmark"
```

### Синтетические векторы

Быстрый прогон по исходным 12 документам использует Python 3 и собранный бинарник.

```bash
python3 tests/benchmark/run_vector_indexes.py "$benchmark" \
  --synthetic --rounds 20 --limit 5
```

Для повторения нагрузочных замеров сгенерируй корпуса. Параметры `--count` и `--min-chars` задают число документов и минимальное число символов в каждом.

```bash
corpora=$(mktemp -d build-benchmark/corpora.XXXXXX)
for count in 50 200 500; do
  for size in 1000 4000 10000; do
    corpus="$corpora/${count}-${size}"
    python3 tests/benchmark/generate_documents.py "$corpus" \
      --count "$count" --min-chars "$size"

    for repeat in 1 2 3; do
      printf '\nДокументов: %s, минимум символов: %s, прогон: %s\n' "$count" "$size" "$repeat"
      python3 tests/benchmark/run_vector_indexes.py "$benchmark" \
        --documents "$corpus" --synthetic --rounds 20 --limit 5
    done
  done
done
```

### Векторы модели

После сборки стенда через CMake в Dev Container запусти `bash run.sh` в отдельном терминале и дождись готовности сервиса эмбеддингов. Во втором терминале запусти стенд с `multilingual-e5-small` на исходном корпусе.

```bash
PYTHONPATH="$PWD/build-devcontainer/python-proto" \
  /opt/local-search-embedding/bin/python tests/benchmark/run_vector_indexes.py \
  build-benchmark/tests/benchmark/vector_indexes_benchmark --rounds 20 --limit 5
```

Для большего корпуса передай `--documents` с путём к папке с `.txt`. Команды для отдельного замера BM25 есть в [инструкции к бенчмаркам](tests/benchmark/README.md).

[Ветка с линейным векторным поиском](https://github.com/mialzh/local-search/tree/vector-search) · [Актуальная версия](https://github.com/mialzh/local-search)
