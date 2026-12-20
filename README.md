# jdanoff search · v2.1

В этой версии BM25-поиск учитывает словоформы русского и английского языков. Например, запрос «указатель» может найти документ со словом «указателями». В сниппете и при просмотре документа подсвечиваются словоформы из исходного текста.

## Запуск

Запусти Docker, открой папку ветки в VS Code и выбери **Dev Containers: Reopen in Container**. Образ устанавливает C++-зависимости, Catch2 3 и библиотеки морфологии `libmorph` и `moonycode`. Для первой сборки нужен интернет. [Dockerfile](.devcontainer/Dockerfile).

В терминале контейнера из корня репозитория собери и запусти сервер.

```bash
cmake -S . -B build-devcontainer -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DBUILD_SERVER=ON -DBUILD_TESTING=ON
cmake --build build-devcontainer --parallel 2
./build-devcontainer/local_search -c configs/static_config.yaml
```

Открой [localhost:8080](http://localhost:8080). Для проверки загрузи файл со словоформой «указателями» и поищи «указатель». В другом терминале можно проверить окружение и запустить тесты.

```bash
local-search-check-env
ctest --test-dir build-devcontainer --output-on-failure
```

## Что изменилось

| Файл | Что в нём |
| --- | --- |
| [lemmatizer.cpp](src/search/lemmatizer.cpp) | Поиск лемм по словарям и преобразование кодировок |
| [search_engine.cpp](src/search/search_engine.cpp) | Группировка лемм запроса и расчёт вкладов BM25 |
| [search_result.hpp](src/search/search_result.hpp) | Результаты поиска со словоформами для подсветки |
| [openapi.yaml](contracts/openapi.yaml) | HTTP-контракт загрузки, поиска и просмотра документа |

[Предыдущая версия v2](https://github.com/mialzh/local-search/tree/search-v2) · [Следующий этап — векторный поиск](https://github.com/mialzh/local-search/tree/vector-search) · [Актуальная версия](https://github.com/mialzh/local-search)
