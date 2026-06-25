# auth-register-service

HTTP-эндпоинт `POST /auth/register` на C++ с сохранением пользователя в PostgreSQL.

## Стек

| Компонент      | Выбор                          |
|----------------|--------------------------------|
| HTTP-сервер    | Boost.Beast (синхронный, пул потоков) |
| JSON           | nlohmann/json                  |
| PostgreSQL     | libpqxx (только параметризованные запросы) |
| Хеш пароля     | argon2id (libsodium)           |
| Логирование    | spdlog (stdout)                |
| Сборка         | CMake; Docker — пакеты Ubuntu (apt), локально — vcpkg или системные |

## Быстрый старт (Docker)

Поднимает PostgreSQL и сервис одной командой:

```bash
docker compose up --build
```

Сервис будет доступен на `http://localhost:8080`. Таблица `users` создаётся
автоматически из [`sql/init.sql`](sql/init.sql) при первом старте контейнера БД.

Проверка здоровья:

```bash
curl -s http://localhost:8080/health
# {"status":"ok"}
```

## Конфигурация (переменные окружения)

| Переменная    | По умолчанию | Описание                  |
|---------------|--------------|---------------------------|
| `DB_HOST`     | `localhost`  | Хост PostgreSQL           |
| `DB_PORT`     | `5432`       | Порт PostgreSQL           |
| `DB_NAME`     | `authdb`     | Имя базы                  |
| `DB_USER`     | `authuser`   | Пользователь БД           |
| `DB_PASSWORD` | `authpass`   | Пароль БД                 |
| `SERVER_PORT` | `8080`       | Порт HTTP-сервера         |
| `LOG_LEVEL`   | `info`       | `trace`/`debug`/`info`/`warn`/`error` |

Пример — [`.env.example`](.env.example).

## Примеры запросов

### 1. Физическое лицо (role по умолчанию → individual)

```bash
curl -i -X POST http://localhost:8080/auth/register \
  -H 'Content-Type: application/json' \
  -d '{
    "username": "ivan_petrov",
    "email": "ivan@example.com",
    "phone": "+79001234567",
    "password": "SecurePass1"
  }'
```

Ответ `200 OK`:

```json
{
  "success": true,
  "message": "User registered successfully.",
  "user": {
    "id": "550e8400-e29b-41d4-a716-446655440000",
    "username": "ivan_petrov",
    "email": "ivan@example.com",
    "role": "individual"
  }
}
```

### 2. Компания-партнёр (business_account)

```bash
curl -i -X POST http://localhost:8080/auth/register \
  -H 'Content-Type: application/json' \
  -d '{
    "username": "ooo_stroymaterial",
    "email": "director@stroymaterial.ru",
    "phone": "+74951234567",
    "password": "CompanyPass1",
    "role": "business_account",
    "company_name": "ООО СтройМатериал",
    "inn": "7712345678"
  }'
```

### 3. Ошибка валидации (400 `validation_error`)

```bash
curl -i -X POST http://localhost:8080/auth/register \
  -H 'Content-Type: application/json' \
  -d '{"username":"","email":"not-an-email","phone":"+7900","password":"short"}'
```

```json
{
  "success": false,
  "error": "validation_error",
  "message": "One or more fields are invalid",
  "details": [
    "username must be 1-64 characters",
    "email is not a valid email address",
    "password must be 8-20 characters"
  ]
}
```

### 4. Запрещённая роль (403 `registration_forbidden`)

```bash
curl -i -X POST http://localhost:8080/auth/register \
  -H 'Content-Type: application/json' \
  -d '{"username":"a","email":"a@b.co","phone":"+700","password":"SecurePass1","role":"admin"}'
```

### 5. Идемпотентность / конфликт (400 `registration_failed`)

Повторите запрос №1 с **теми же** данными — вернётся `200 OK` (идемпотентность,
дубликат не создаётся). Запрос с тем же `username` или `email`, но **другими**
данными вернёт `400 registration_failed`.

## Коды ответов

| HTTP | Код ошибки               | Когда                                            |
|------|--------------------------|--------------------------------------------------|
| 200  | —                        | Пользователь создан или уже существует (идемпотентно) |
| 400  | `validation_error`       | Невалидные поля                                  |
| 400  | `registration_failed`    | username/email заняты другим пользователем       |
| 403  | `registration_forbidden` | Запрещённая роль (например `admin`)              |
| 500  | `internal_error`         | Внутренняя ошибка (в т.ч. недоступность БД)       |

## Ключевые решения

- **Безопасность от SQL-инъекций.** Все обращения к БД — только через
  параметризованные запросы libpqxx (`exec_params`, плейсхолдеры `$1..$N`).
  Пользовательский ввод никогда не конкатенируется в SQL.
- **Хеширование пароля.** argon2id через libsodium (`crypto_pwhash_str`),
  параметры `INTERACTIVE`. Хранится только хеш (соль и параметры — внутри строки
  хеша). Plaintext-пароль в БД не попадает.
- **Идемпотентность.** Вставка перехватывает нарушение уникальности; если
  существующий пользователь полностью совпадает с запросом (включая проверку
  пароля по хешу), запрос считается успешным (`200`), дубликат не создаётся.
  Корректно обрабатывается гонка двух одновременных одинаковых запросов.
- **Валидация vs запрещённая роль.** Неизвестная роль (`admin` и пр.) →
  `403 registration_forbidden`; прочие нарушения формата/длины →
  `400 validation_error`.
- **Отказоустойчивость БД.** Пул соединений с переподключением; ошибки
  подключения и выполнения запросов логируются и возвращают `500`, сервер не
  падает.

## Локальная сборка (без Docker)

Требуется [vcpkg](https://github.com/microsoft/vcpkg) и переменная `VCPKG_ROOT`.

```bash
cmake --preset default
cmake --build build
DB_HOST=localhost DB_USER=authuser DB_PASSWORD=authpass DB_NAME=authdb \
  SERVER_PORT=8080 ./build/auth_register_service
```

Либо на системных пакетах (Ubuntu/Debian), без vcpkg:

```bash
sudo apt install -y g++ cmake ninja-build pkg-config \
  libboost-dev libboost-system-dev libpqxx-dev libsodium-dev \
  nlohmann-json3-dev libspdlog-dev
cmake -B build -S . -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Структура проекта

```
src/
  main.cpp          — точка входа, сборка зависимостей, запуск сервера
  config.*          — чтение конфигурации из переменных окружения
  http_server.*     — HTTP-сервер на Boost.Beast, маршрутизация
  auth_handler.*    — разбор JSON, формирование ответов
  validation.*      — валидация запроса по спецификации
  auth_service.*    — бизнес-логика регистрации, идемпотентность
  db_pool.*         — потокобезопасный пул соединений PostgreSQL
  password.*        — argon2id хеширование (libsodium)
  models.hpp        — структуры данных
sql/init.sql        — схема таблицы users
Dockerfile          — сборка на системных пакетах Ubuntu (apt)
docker-compose.yml  — PostgreSQL + сервис
test_requests.ps1   — smoke-тесты эндпоинта (PowerShell)
```

## Тесты

При запущенном сервисе:

```powershell
.\test_requests.ps1
```

Скрипт прогоняет 7 сценариев: создание, идемпотентный повтор, конфликт
(`registration_failed`), `business_account`, отсутствие `company_name`,
запрещённую роль (`403`) и ошибку валидации.
