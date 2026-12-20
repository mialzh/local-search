# jdanoff search · векторный поиск

Эта версия добавляет семантический режим к BM25 с русской и английской лемматизацией. Веб-интерфейс переключает запрос между `/search` («По словам») и `/search/vector` («По смыслу»).

## Как устроен семантический поиск

1. C++-движок делит текст документа на чанки, сохраняя их байтовые границы.
2. Python-сервис вычисляет 384-мерные эмбеддинги чанков и запросов моделью `multilingual-e5-small`. C++ обращается к нему по gRPC.
3. Индекс сравнивает вектор запроса со всеми чанками по евклидову расстоянию. В выдачу попадает по одному результату на документ с отрывком из ближайшего чанка.

| Файл | Что в нём |
| --- | --- |
| [vector_search_engine.cpp](src/vector_search/vector_search_engine.cpp) | Разбиение на чанки, индексация и выдача |
| [vector_index.cpp](src/vector_search/vector_index.cpp) | Линейный поиск и выбор лучшего чанка каждого документа |
| [embedding.proto](contracts/embedding.proto) | gRPC-контракт эмбеддингов |
| [server.py](embedding_service/server.py) | Python-сервис с моделью |

## Запуск

Запусти Docker и открой папку ветки в VS Code через **Dev Containers: Reopen in Container**. Запусти приложение в терминале контейнера.

```bash
bash run.sh
```

[Скрипт](run.sh) собирает сервер, запускает сервис эмбеддингов и затем поднимает HTTP-сервер. Открой [localhost:8080](http://localhost:8080), загрузи `.txt` и попробуй оба режима. `Ctrl+C` останавливает оба процесса.

Инструкция с требованиями и проверкой HTTP есть в [SETUP.md ветки main](https://github.com/mialzh/local-search/blob/main/SETUP.md).

[Предыдущая версия v2.1](https://github.com/mialzh/local-search/tree/search-v2.1) · [Эксперимент с KD-деревом](https://github.com/mialzh/local-search/tree/vector-kd-tree-search)
