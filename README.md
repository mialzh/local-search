# jdanoff search · v2

Вторая версия локального поисковика на C++20. Она добавляет к BM25 позиционный индекс, сниппеты вокруг совпадений и страницу просмотра исходного документа.

- Для каждого вхождения индекс хранит номер токена и байтовые границы в исходном UTF-8.
- Сниппет выбирает окно вокруг совпадений и добавляет многоточия там, где текст был обрезан.
- Из выдачи можно открыть документ целиком и включить подсветку совпадений.

## Запуск

В терминале Bash из корня ветки открой контейнер с userver. Под Windows эти команды можно выполнить в WSL с доступом к Docker.

```bash
docker run --rm -it \
  --user root \
  -p 127.0.0.1:8080:8080 \
  -v "${PWD}:/work" -w /work --entrypoint bash \
  ghcr.io/userver-framework/ubuntu-22.04-userver:latest
```

В терминале контейнера установи зависимости, собери и запусти сервер.

```bash
apt-get update
apt-get install -y cmake ninja-build libicu-dev nlohmann-json3-dev
cmake -S . -B build-server -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SERVER=ON -DBUILD_TESTING=OFF
cmake --build build-server --parallel 2
./build-server/local_search -c configs/static_config.yaml
```

Открой [localhost:8080](http://localhost:8080). Загрузи текст с повторяющимися словами, найди его по одному из них и открой документ из выдачи. JSON-файлы документов хранятся в `data/documents/`, индекс восстанавливается из них при старте.

## Где смотреть реализацию

| Файл | Что в нём |
| --- | --- |
| [inverted_index.hpp](src/search/inverted_index.hpp) | Posting со списком вхождений |
| [snippet.cpp](src/search/snippet.cpp) | Выбор окна вокруг совпадений с учётом границ UTF-8 |
| [open_document_handler.cpp](src/http/open_document_handler.cpp) | Выдача исходного текста через `GET /documents/{document_id}` |
| [document-viewer.mjs](web/document-viewer.mjs) | Просмотр текста и подсветка |

В [тестах ядра](tests/unit/) есть проверки позиций и сниппетов. Для сборки тестов нужен Catch2 3 и `-DBUILD_TESTING=ON`.

[Предыдущая версия v1](https://github.com/mialzh/local-search/tree/search-v1) · [Следующая версия v2.1](https://github.com/mialzh/local-search/tree/search-v2.1) · [Актуальная версия](https://github.com/mialzh/local-search)
