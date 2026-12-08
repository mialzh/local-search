# Сравнение векторных индексов

В `documents/` лежат 12 русско- и англоязычных документов, а в `queries.txt` — вопросы к ним. Для нагрузочного замера генератор по умолчанию создаёт **500 документов от 10 000 символов каждый**. Флаги `--count` и `--min-chars` управляют размером выборки. Документы содержат повторяющиеся фрагменты исходного корпуса.

В терминале Dev Container из корня проекта собери стенд:

```bash
cmake -S . -B build-benchmark -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SERVER=OFF -DBUILD_TESTING=OFF
cmake --build build-benchmark --target bm25_benchmark vector_indexes_benchmark --parallel 2
python3 tests/benchmark/generate_documents.py build-benchmark/long-documents
```

## BM25 с лемматизацией

`bm25_benchmark` использует штатный `SearchEngine` из `search_core`, включая русскую и английскую лемматизацию. Для замера он записывает копии документов в отдельное пустое хранилище. Последние два аргумента задают лимит выдачи и число повторов.

```bash
build-benchmark/tests/benchmark/bm25_benchmark \
    build-benchmark/long-documents tests/benchmark/queries.txt \
    "$(mktemp -d build-benchmark/bm25-store.XXXXXX)" 5 10
```

Стенд отдельно замеряет `Restore()` и поиск. В поиск входят обработка запроса, BM25, чтение итоговых документов и сниппеты. HTTP и время первоначальной записи копий документов не входят в замер. Сервер и сервис эмбеддингов для BM25 запускать не нужно.

## Векторные индексы

Для проверки с `multilingual-e5-small` запусти `bash run.sh` в отдельном терминале и дождись готовности сервиса. Затем выполни:

```bash
PYTHONPATH="$PWD/build-devcontainer/python-proto" \
    /opt/local-search-embedding/bin/python tests/benchmark/run_vector_indexes.py \
    build-benchmark/tests/benchmark/vector_indexes_benchmark \
    --documents build-benchmark/long-documents --rounds 10
```

Для запуска офлайн передай `--synthetic`. Такой прогон строит 384-мерные векторы из хешей слов:

```bash
python3 tests/benchmark/run_vector_indexes.py build-benchmark/tests/benchmark/vector_indexes_benchmark \
    --documents build-benchmark/long-documents --synthetic --rounds 10
```

Без `--documents` стенд берёт исходные 12 файлов. Флаги `--limit` и `--rounds` задают размер выдачи и число повторов. Перед замером стенд сверяет ID документов, границы чанков и расстояния. Он отдельно выводит время построения KD-дерева и среднее время поиска каждого индекса на одних и тех же готовых эмбеддингах. Время подготовки эмбеддингов и HTTP-запросов в замер поиска не входит.
