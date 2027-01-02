# Yingmao — архитектура движка

«Теневой кот» (Yingmao) — лёгкий C++17-движок инференса моделей **Kotik Mur** для собственного формата
**`.mur` (MurPack)**. Без внешних зависимостей и без CUDA: CPU (AVX2/FMA, AVX-512, AVX-VNNI) и Vulkan
(AMD/Intel/NVIDIA, проверено на AMD Vulkan/RADV). Схема ниже построена по фактическим исходникам
репозитория (`main.cpp`, `model.h`, `murpack.h`, `tokenizer.h`, `cpu.h`, `vulkan_backend.h`,
`server.h`, `calc.h`, `webui.h`, `shaders/`).

## Схема компонентов

```mermaid
flowchart TD
    subgraph CLI["CLI / запуск — main.cpp"]
        A1["Разбор флагов<br/>--gpu, --gpu-full, --q8/--q4/--f32,<br/>--threads, --serve, --temp, --greedy"]
        A2["Генерация в терминал<br/>(encode → prefill → decode)"]
        A1 --> A2
    end

    subgraph FMT["Формат и токенизатор"]
        M1["murpack.h — MurPack v1 (.mur, mmap)<br/>конфиг JSON + тензоры + токенизатор"]
        T1["tokenizer.h — byte-BPE 65 536<br/>(GPT-2-стиль: vocab + merges)"]
    end

    subgraph CORE["Модель — model.h"]
        C1["MurModel:<br/>GLA + GQA (full_attention_interval)<br/>RMSNorm, RoPE, QK-norm, SwiGLU, n-gram PLE<br/>block_scale; dense и MoE"]
        C2["Веса: f32 / f16 / bf16 / q8_0 (блок 32) / q4<br/>ленивые эксперты MoE (q8_view)"]
        C3["CPU-путь: пул потоков,<br/>AVX2/FMA, AVX-512/VNNI, AVX-VNNI<br/>(runtime dispatch) — cpu.h"]
        C4["Vulkan-путь — vulkan_backend.h:<br/>--gpu (гибрид: крупные matvec на GPU)<br/>--gpu-full (все слои, GLA/внимание,<br/>KV/GLA-состояние, lm_head на GPU)"]
        C5["SPIR-V шейдеры — shaders/*.comp, shaders_spv.h:<br/>matvec q8/q4/f32, attn_full, gla_core,<br/>rmsnorm, silu_mul, conv_gelu, qk_prep, ..."]
    end

    subgraph INSTR["Инструменты и UI"]
        K1["calc.h — калькулятор и конвертер единиц<br/>(без eval; тег calc в ответе)"]
        W1["webui.h — встроенный веб-чат<br/>(настройки, Википедия/интернет)"]
    end

    subgraph SRV["HTTP-сервер — server.h"]
        S1["OpenAI-совместимый API:<br/>GET /health, GET/POST /props,<br/>GET /v1/models, POST /v1/models/load,<br/>POST /v1/calc,<br/>POST /v1/completions,<br/>POST /v1/chat/completions (+SSE)"]
        S2["Сэмплер: temperature, top-k, top-p, greedy, seed"]
        S3["Один поток, запросы последовательно; статика / — веб-чат"]
    end

    A1 --> M1
    A1 --> T1
    M1 --> C1
    C1 --> C2
    C1 --> C3
    C1 --> C4
    C4 --> C5
    A1 --> S1
    C1 --> S1
    S1 --> S2
    S3 --> S1
    S1 --> K1
    S3 --> W1
    W1 --> S1
    A2 --> C1
```

## Backend, квантование, API

| Направление | Реализовано | Примечание |
|---|---|---|
| **CPU** | AVX2+FMA, AVX-512, AVX-512·VNNI, AVX-VNNI (авто-выбор ISA, `YINGMAO_ISA`), пул потоков | AVX-512/VNNI-ядра готовы, на тестовом CPU работает AVX2-путь |
| **Vulkan** | GEMV q8/q4/f32, fused qkv и w1/w3, шейдеры в `shaders/`, `shaders_spv.h` | `--gpu` — гибрид (крупные matvec), `--gpu-full` — все слои/внимание/GLA/нормы/логиты на GPU; контекст 8192 по умолчанию (до 32768 через `YINGMAO_CTX`) |
| **Квантование** | f32, f16, bf16, q8_0 (блок 32 int8 + f16 scales), q4 (блок 32, экспериментально) | q8_0 читается из `.mur` напрямую (mmap, без переквантования) |
| **Формат** | MurPack v1 `.mur`: конфиг + тензоры + BPE-токенизатор в одном файле | `convert_mur_to_murpack.py` / `export_ckpt_to_murpack.py` — в репозитории Kotik-Mur |
| **API** | `/v1/models`, `/v1/models/load`, `/v1/completions`, `/v1/chat/completions` (обычные и SSE), `/v1/calc`, `/health`, `/v1/health`, `/props` | OpenAI-совместимый стиль, один поток, запросы последовательно |
| **Инструменты** | калькулятор/конвертер единиц (`calc.h`, `/v1/calc`, тег `<calc>`), авто-подсказка в промпт, дата/время | без eval и без доступа к системе |
| **Веб-чат** | `webui.h`, `--serve PORT` — тёмный интерфейс | переключатели «Интернет» и «Википедия» для совместимых моделей (в имени `sft`/`kotik`/`wiki` или `YINGMAO_WIKI_CAPABLE=1`), по умолчанию выключены |

## Статус возможностей

Реализовано и проверено:
- загрузка `.mur` (mmap), byte-BPE 65 536, forward GLA + GQA, сверка логитов с PyTorch Mur-150M (max|diff| 6e-5, корреляция 1.000000);
- CPU-бэкенд (q8/q4/f32), батчевый префилл dense (q8-ядро на 4 токена);
- Vulkan-бэкенд: `--gpu`, `--gpu-full` (Vulkan/RADV), 23 теста на GPU без ошибок;
- HTTP/OpenAI-совместимый API + SSE, встроенный веб-чат, калькулятор/единицы, дата/время;
- MoE-загрузка (ленивые эксперты `q8_view`) и батчевый префилл MoE (роутер по токенам, группировка по экспертам).

В работе (`README_full.md`, раздел статуса):
- MTP-спекулятивное декодирование (черновик MTP + батчевая проверка 2 токенов) — **не реализовано** (`model.h`: «MTP не реализованы»);
- дальнейшая оптимизация Vulkan (fused-ядра, батчевый префилл на GPU, RoPE-таблица, attn/GLA);
- улучшение q4 (асимметричная/блочная 16) или отказ от q4;
- проверка AVX-512/VNNI-ядер на целевом железе (Zen 4/5, AVX-VNNI);
- поддержка GGUF/llama.cpp (архитектура `mur`) — отдельный репозиторий `Kotik-Mur-llama.cpp`;
- Mur-1B MoE-вариант как продуктовая модель.

## Производительность

Замеры и условия — в [BENCHMARKS.md](BENCHMARKS.md); график генерации — [`docs/assets/speed.png`](assets/speed.png).
