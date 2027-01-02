# Yingmao — «Теневой кот»

Лёгкий движок инференса **Kotik Mur** (Librenox) для собственного формата **`.mur` (MurPack)**.
C++17, без внешних зависимостей, без CUDA: **CPU (AVX2 / AVX-512 / VNNI)** и **Vulkan** (AMD/Intel/NVIDIA).

- 📦 Модели и архитектура: [Librenox/Kotik-Mur](https://github.com/Librenox/Kotik-Mur)
- 📱 Приложение Android: [Librenox/Yingmao-Mobile](https://github.com/Librenox/Yingmao-Mobile)
- 🤗 Веса моделей: [Librenox/Kotik-Mur-1B](https://huggingface.co/Librenox/Kotik-Mur-1B), [Librenox/Kotik-Mur-150M](https://huggingface.co/Librenox/Kotik-Mur-150M)
- 💬 Telegram-канал: [t.me/Librenox](https://t.me/Librenox)
- 💛 Поддержать проект: [dalink.to/librenox](https://dalink.to/librenox)


## Возможности

- Формат `.mur` (MurPack v1): один файл — веса + токенизатор (byte-BPE 65 536), q8_0 (блок 32 int8 + f16 scale), f16, f32, bf16.
- Архитектура Mur: GLA + GQA, RMSNorm, RoPE, QK-norm, SwiGLU, n-gram PLE, MTP-голова.
- Режимы: `--gpu` (Vulkan), `--gpu-full`, CPU по умолчанию; `--q8`, `--q4`, `--f32`.
- CLI-генерация, встроенный веб-чат (`--serve PORT`, тёмный интерфейс) и OpenAI-совместимый API:
  `/v1/models`, `/v1/completions`, `/v1/chat/completions`, `/health`, `/props`.
- В веб-чате: если модель совместима с Википедией (в имени `sft`/`kotik`/`wiki` или `YINGMAO_WIKI_CAPABLE=1`),
  в «Настройках» появляются два переключателя — **«Включить интернет»** и **«Включить Википедию»**,
  по умолчанию оба выключены.

## Документация

- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) — схема компонентов движка, backend/квантование/API, статус возможностей;
- [docs/BENCHMARKS.md](docs/BENCHMARKS.md) — замеры генерации и префилла (CPU/Vulkan), [график](docs/assets/speed.png).

## Сборка

```bash
cmake -S . -B build -DYINGMAO_VULKAN=ON
cmake --build build -j
```

Нужны: компилятор C++17, CMake ≥ 3.16, опционально Vulkan headers + libvulkan (для GPU).
Без Vulkan собирается CPU-версия.

## Запуск

```bash
# CLI
./build/yingmao -m mur-1b-sft-v5-q8.mur -p "Привет!" -n 64 --threads 4 --temp 0.7

# Веб-чат + API
./build/yingmao -m mur-1b-sft-v5-q8.mur --serve 8080 --threads 4

curl http://127.0.0.1:8080/v1/chat/completions \
  -H 'Content-Type: application/json' \
  -d '{"model":"mur","messages":[{"role":"user","content":"Привет!"}],"max_tokens":64}'
```

Флаги: `--gpu`, `--gpu-full`, `--q8`, `--q4`, `--f32`, `--threads N`, `--serve PORT`, `--greedy`, `--seed N`.
Переменные: `YINGMAO_THREADS`, `YINGMAO_ISA=scalar|avx2|vnni|avx512`, `YINGMAO_CTX`, `YINGMAO_WIKI_CAPABLE=0|1`.

## Где взять модель

Веса `.mur` (q8):
- Mur-1B SFT v5 — https://www.kaggle.com/datasets/mrkashak/mur-1b-sft-v5-q8-mur
- Mur-150M — см. [Librenox/Kotik-Mur](https://github.com/Librenox/Kotik-Mur)

## Участие ИИ

Проект разрабатывается командой **Librenox** при участии ИИ-ассистента:
код, документация, тесты и обучение — быстрее и без ошибок.

## Лицензия

Код движка — **MIT** (см. `LICENSE`). Модели и веса — условия Mur (см. репозиторий [Librenox/Kotik-Mur](https://github.com/Librenox/Kotik-Mur)).

## Встроенный калькулятор и конвертер единиц (инструменты)

Для более точных ответов Yingmao использует инструменты: арифметика и перевод единиц считаются детерминированно (без eval и без доступа к системе), а модель лишь формулирует ответ.

- **Авто-подсказка в промпт**: если в запросе есть выражение (`17*23`, `25+17`, `(2+2)*2`) или перевод единиц (`15 км в метры`, `100 C to F`, `3 часа в минуты`), движок/приложение добавляет в системный контекст строку `Калькулятор: <выражение> = <результат>`.
- **Тег `<calc>...</calc>`**: модель может сама запросить вычисление. В ответах CLI и HTTP (`/v1/completions`, `/v1/chat/completions`) тег автоматически заменяется на результат; если модель написала `<calc>17*23</calc>`, получится `391`.
- **HTTP-эндпоинт**: `POST /v1/calc` с телом `{"expr":"17*23"}` → `{"expr":"17*23","value":"391"}`.
- **Возможности**: `+ - * / % ^ ( )`, `sqrt`, `abs`, `round`, `floor`, `ceil`, `sin/cos/tan`, `ln/log`, `pi`, `e`; единицы длины, массы, времени, объёма, температуры (C/F/K) и данных (байт/КБ/МБ/ГБ), русские и английские названия (`в`/`во`/`to`), запятая как десятичный разделитель.
- **Пример**: «Сколько будет 17*23? Ответь только числом.» → в промпт добавляется `Калькулятор: 17*23 = 391.`; «15 км в метры» → `15 км = 15000 м`.
- **Дата и время**: на вопросы «Какая сегодня дата?», «Какой сейчас год?», «Который час?» движок/приложение отвечают точным текущим значением (системные часы устройства), 

То же самое реализовано в Android-приложениях Yingmao и Аква (`Calculator.kt`: пред-детект выражений/единиц, обработка `<calc>` вторым проходом и точный фолбэк, если модель ошиблась).

## Поддержать проект

Если вам понравился проект и он оказался полезным — поставьте ⭐ звёздочку этому репозиторию. Это помогает другим найти Librenox и мотивирует развивать проект дальше.
