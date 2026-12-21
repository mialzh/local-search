# jdanoff search

Локальный поисковик по своим `.txt`-документам на C++20. Загрузи файл, найди его по словам или по смыслу и открой документ из выдачи. Документы и индексы обрабатываются локально.

| Режим | Как работает |
| --- | --- |
| **По словам** | ICU разбивает текст на токены. Лемматизатор учитывает словоформы русского и английского языков. Инвертированный индекс хранит позиции вхождений, BM25 ранжирует документы, а позиции помогают строить сниппеты вокруг совпадений. |
| **По смыслу** | C++-сервер разбивает документы на чанки и получает 384-мерные эмбеддинги от Python-сервиса с `multilingual-e5-small` по gRPC. Поиск сравнивает вектор запроса со всеми чанками и возвращает один результат на документ по его ближайшему чанку. |

## Быстрый запуск

Нужны Docker и VS Code с расширением Dev Containers. Для первой сборки образа нужен интернет. Зависимости и модель устанавливаются при сборке контейнера.

1. Открой папку репозитория в VS Code и выбери **Dev Containers: Reopen in Container**. Если образ уже собран для более ранней версии проекта, выбери **Dev Containers: Rebuild and Reopen in Container**.
2. В терминале контейнера выполни `bash run.sh`. Скрипт собирает C++-сервер, генерирует Python-модули из `.proto` и запускает оба процесса. `Ctrl+C` останавливает их.
3. Открой [localhost:8080](http://localhost:8080). Загрузи UTF-8-файл `.txt`, попробуй найти его по слову из текста и переключись на «По смыслу», чтобы попробовать поиск по переформулированному запросу.

В [SETUP.md](SETUP.md) собраны шаги для чистой установки, проверка обоих режимов через HTTP и подсказки при запуске.

## Что посмотреть в коде

| Путь | Что там |
| --- | --- |
| [`src/search/`](src/search/) | Токенизация, лемматизация, позиционный индекс, BM25 и сниппеты |
| [`src/vector_search/`](src/vector_search/) | Разбиение на чанки, интерфейс эмбеддера и поиск ближайших документов |
| [`src/components/`](src/components/) и [`src/http/`](src/http/) | HTTP-сервер на userver, gRPC-клиент и работа с обоими индексами |
| [`embedding_service/server.py`](embedding_service/server.py) | Python-сервис, который вычисляет эмбеддинги запросов и чанков |
| [`web/`](web/) | Загрузка документов, переключатель режимов поиска и просмотр текста |

Документы сохраняются в `data/documents/` в JSON. Индексы хранятся в памяти и пересобираются при старте. При восстановлении векторного индекса эмбеддинги документов вычисляются заново.

HTTP-маршруты включают `POST /documents`, `GET /documents/{document_id}`, `GET /search`, `GET /search/vector` и `GET /health`. [OpenAPI](contracts/openapi.yaml) описывает загрузку, чтение и лексический поиск. Обработчик семантического поиска находится в [`src/http/vector_search_handler.cpp`](src/http/vector_search_handler.cpp), а схема gRPC в [`contracts/embedding.proto`](contracts/embedding.proto).

## Проверки

После `bash run.sh` собери тесты и запусти CTest во втором терминале контейнера.

```bash
cmake --build build-devcontainer --target search_tests --parallel 2
ctest --test-dir build-devcontainer --output-on-failure
```

Для проверок JavaScript нужен Node.js 20 или новее.

```bash
node --test tests/web/*.test.mjs
```

## Как развивался проект

- [v1](https://github.com/mialzh/local-search/blob/search-v1/README.md) — BM25, хранение документов и веб-интерфейс.
- [v2](https://github.com/mialzh/local-search/blob/search-v2/README.md) — позиции вхождений, сниппеты вокруг совпадений и просмотр документа.
- [v2.1](https://github.com/mialzh/local-search/blob/search-v2.1/README.md) — русская и английская лемматизация.
- [Векторный поиск](https://github.com/mialzh/local-search/blob/vector-search/README.md) — поиск по смыслу с отдельным gRPC-сервисом эмбеддингов и переключателем в интерфейсе.
- [KD-дерево и бенчмарки](https://github.com/mialzh/local-search/blob/vector-kd-tree-search/README.md#результаты-бенчмарков) — результаты сравнения KD-дерева с линейным поиском и команды запуска стенда.

Статьи и следующие задачи собраны в [TODO.md](TODO.md).
