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

## Бенчмарки

Стенд сравнивает выдачу двух индексов на одинаковых векторах, сверяет ID документов, границы чанков и расстояния. Он отдельно замеряет построение дерева и поиск по готовым векторам.

Для быстрой проверки запусти стенд с синтетическими векторами в терминале Dev Container.

```bash
cmake -S . -B build-benchmark -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SERVER=OFF -DBUILD_TESTING=OFF
cmake --build build-benchmark --target vector_indexes_benchmark --parallel 2
python3 tests/benchmark/run_vector_indexes.py \
  build-benchmark/tests/benchmark/vector_indexes_benchmark --synthetic --rounds 10
```

[Инструкция к бенчмаркам](tests/benchmark/README.md) описывает также прогон с моделью `multilingual-e5-small`, выборку большего размера и отдельные замеры BM25.

[Ветка с линейным векторным поиском](https://github.com/mialzh/local-search/tree/vector-search) · [Актуальная версия](https://github.com/mialzh/local-search)
