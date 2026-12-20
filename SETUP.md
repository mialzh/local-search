# Запуск jdanoff search

Эта инструкция относится к `main`. Приложение запускается в Dev Container и состоит из HTTP-сервера на C++ и Python-сервиса эмбеддингов.

## Что понадобится

- Git и VS Code с расширением **Dev Containers**.
- Запущенный Docker. На Linux подойдёт Docker Engine, на Windows — Docker Desktop с движком Linux-контейнеров. Команда `docker version` в обычном терминале должна показывать версию в секции `Server`.
- Интернет для первой сборки образа. [Dockerfile](.devcontainer/Dockerfile) устанавливает C++- и Python-зависимости и скачивает `multilingual-e5-small`. Модель работает на CPU.

## Первый запуск

1. Клонируй репозиторий и перейди в его корень.

   ```bash
   git clone https://github.com/mialzh/local-search.git
   cd local-search
   ```

2. Открой эту папку в VS Code. В палитре команд выбери **Dev Containers: Reopen in Container**. Когда нужно пересобрать имеющийся образ, используй **Dev Containers: Rebuild and Reopen in Container**.
3. Когда контейнер откроется, запусти приложение в его терминале.

   ```bash
   bash run.sh
   ```

4. Открой [localhost:8080](http://localhost:8080). Загрузи текстовый файл в UTF-8 с расширением `.txt` и попробуй режимы «По словам» и «По смыслу».

[`run.sh`](run.sh) собирает сервер в `build-devcontainer/`, генерирует Python-модули из `contracts/embedding.proto` и запускает gRPC-сервис на `127.0.0.1:50051` внутри контейнера. После его готовности поднимается HTTP-сервер на порту `8080`. `Ctrl+C` останавливает оба процесса.

Загруженные документы хранятся в `data/documents/` на диске рабочей копии. При перезапуске сервер пересобирает оба индекса из сохранённых документов. Восстановление векторного индекса включает повторное вычисление эмбеддингов.

## Проверка через HTTP

Пока `run.sh` работает, открой второй терминал в контейнере и проверь доступность сервера. Ожидаемый ответ — `ok`.

```bash
curl -fsS http://localhost:8080/health
```

Загрузи тестовый документ и выполни по запросу в каждом режиме. Документ появится в коллекции приложения.

```bash
demo_document=$(mktemp --suffix=.txt)
printf '%s\n' 'Умные указатели освобождают память автоматически.' > "$demo_document"
curl -fsS -F "file=@$demo_document;filename=demo-pointers.txt" http://localhost:8080/documents
rm -- "$demo_document"

curl -fsS --get --data-urlencode 'q=указатели' --data-urlencode 'limit=5' \
  http://localhost:8080/search
curl -fsS --get --data-urlencode 'q=автоматическое управление памятью в C++' --data-urlencode 'limit=5' \
  http://localhost:8080/search/vector
```

## Тесты

После первого запуска собери тесты C++ из корня проекта в терминале контейнера.

```bash
cmake --build build-devcontainer --target search_tests --parallel 2
ctest --test-dir build-devcontainer --output-on-failure
```

В терминале с Node.js 20 или новее можно отдельно запустить тесты клиента API и интерфейса.

```bash
node --test tests/web/*.test.mjs
```

## Если запуск остановился

| Что видно | Что проверить |
| --- | --- |
| VS Code не может подключиться к Docker | Запусти Docker и проверь секцию `Server` в выводе `docker version`, затем снова открой папку в контейнере. |
| `run.sh` предлагает открыть проект в devcontainer, хотя терминал уже внутри контейнера | Скрипт проверяет наличие `/opt/local-search-embedding/bin/python`. Если открыт старый образ, выбери **Dev Containers: Rebuild Container**. Если открыт обычный Docker-контейнер, открой папку репозитория в VS Code и выбери **Dev Containers: Reopen in Container**. |
| В журнале VS Code есть `ENOENT` для `build-server/.cmake/api/v1/reply/…` | CMake Tools пытается прочитать сгенерированный файл из прежней сборки. Запускай приложение через `bash run.sh` в актуальном контейнере. Скрипт использует `build-devcontainer/`. |
| Первый запуск контейнера остановился при загрузке | Посмотри, какой этап указан в журнале Dev Containers. Образ загружает зависимости и модель из внешних источников. |
| `Port 8080 is already in use` или `Port 50051 is already in use` | Останови процесс, который уже занял этот порт внутри контейнера. Если конфликт только на стороне VS Code при пробросе `8080`, посмотри фактический локальный порт во вкладке **Ports**. |
