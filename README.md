# Описание

Клиент-серверный чат с шифрованием.

## Структура

- `include/` — публичные заголовки;
- `src/` — исходный код;
- `client_app` — клиентское приложение;
- `server_app` — серверное приложение.

## Сборка

```
cmake -S . -B build
cmake --build build
```

## Запуск

```
build\server_app.exe
build\client_app.exe
```

## Используемые библиотеки

- Threads
- OpenSSL
- SQLite3
