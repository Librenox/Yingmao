# Теневой кот (Yingmao) — движок Librenox

Имя движка: **Теневой кот / Yingmao**. Формат моделей: **MurPack**, расширение **`.mur`**.

## Состав
- `convert_mur_to_murpack.py` — конвертер Mur (config.json + model.safetensors + tokenizer.json) в `.mur`
  (f16 / bf16 / f32 / q8_0).
- Спецификация `.mur` — в шапке конвертера и ниже.
- `engine/` — C++ рантайм (MVP: CPU, затем Vulkan).

## Формат .mur (MurPack v1)
```
0x00  8      magic "MURPACK1"
0x08  u32 LE header_len
0x0C  ...    JSON header (utf-8)
data         тензоры, каждый выровнен на 64 байта (offset от начала data)
```
JSON header:
```json
{"format":"murpack","version":1,"arch":"mur","name":"mur-150m",
 "config":{ ...MurConfig... },
 "tokenizer":{"type":"byte_bpe","vocab":["<|pad|>",...],"merges":["Ġ Ð",...],
              "bos":1,"eos":2,"pad":0,"special_tokens":{"<|pad|>":0,...}},
 "tensors":[{"name":"model.embed_tokens.weight","dtype":"f16","shape":[65536,768],
             "offset":0,"nbytes":100663296}, ...]}
```
Тензоры хранятся под исходными именами `state_dict` модели Mur (без переименований):
`model.embed_tokens.weight`, `model.norm.weight`, `model.layers.{i}.{attn_norm,ffn_norm,attn.*,ffn.*,block_scale}`,
`model.ngram_ple.{table,proj}.weight`. При `q8_0`: блок 32 значения → 32 int8 + f16 scale (scale-ы в конце тензора).

## Архитектура Mur (для рантайма)
- слой `i`: `i % full_attention_interval == interval-1` → GQA + RoPE(θ=1e6, adjacent) + QK RMSNorm;
  иначе GLA: q/k/v → depthwise causal conv1d(kernel=4, pad left 3)+gelu → QK RMSNorm →
  g=-softplus(gate_proj(x)) → S_t = exp(g_t) S_{t-1} + k_t^T v_t, o_t = (q_t/√D) S_t.
- FFN SwiGLU; RMSNorm pre; block_scale умножает (attn_out + ffn_out); финальный RMSNorm.
- n-gram PLE (max_n=3, heads=8, buckets=65536, dim=16): хеши n-грамм токенов → таблица → proj → складывается с эмбеддингом.
- Спецтокены: 0 pad, 1 bos, 2 eos.

## Два формата
Приоритет: **сначала AMD** — родной движок «Теневой кот» и Vulkan под RDNA (`.mur`), потом GGUF/llama.cpp для NVIDIA/Intel.
Про AMD все забыли — наш тезис: современный ИИ должен запускаться на видеокартах AMD без CUDA.

- **MurPack `.mur`** — родной формат движка «Теневой кот» (Yingmao): без зависимостей, C++17, CPU сейчас / Vulkan позже (AMD, а также NVIDIA/Intel через Vulkan).
  Поддерживает f16/bf16/f32/q8_0; всё внутри одного файла (веса, конфиг, токенизатор).
- **GGUF** — для экосистемы llama.cpp (Ollama, LM Studio и т.п.): для тех, у кого не AMD или привычный софт.
  Конвертер `convert_mur_to_gguf.py` и спецификация `MUR_ARCH.md` — в `/mnt/a/mur_llamacpp/`; нужна C++-интеграция
  архитектуры `mur` в llama.cpp (ветка/форк), после неё `.mur` и GGUF конвертируются друг в друга.

## Дорожная карта
- [x] MurPack-конвертер и спецификация
- [x] MVP C++ CPU: загрузка .mur, BPE-токенизатор, forward (full attn + GLA), генерация
- [x] сверка логитов с PyTorch (Mur-150M): max|diff| 6e-5 (f32), корреляция 1.000000, токенизатор совпадает
- [x] CPU-бэкенд: AVX2+FMA, многопоточность, q8-веса (150M: 199 ток/с, 1B: 35 ток/с на i3-12100F)
- [x] AVX-512 + AVX512-VNNI ядра (AMD Zen 4/5), AVX-VNNI (Intel), авто-выбор ISA — готовы, ждут проверки на самом железе (на i3 работает AVX2-путь)
- [ ] улучшить q4 (асимметричная/блочная 16) или убрать; батчевый префилл (VNNI)
- [x] Vulkan-бэкенд (AMD RDNA, RADV): GEMV q8/q4/f32, fusion матриц qkv и w1/w3
- [x] сервер с HTTP/OpenAI-совместимым API (`/v1/completions`, `/v1/chat/completions`, стриминг SSE, `/v1/models`, `/health`)
- [x] Vulkan full-GPU проход (`--gpu-full`): все слои, внимание/GLA, нормы, активации и KV/GLA-состояние на GPU, один command buffer на токен (включая lm_head/логиты)
- [x] Vulkan: ускоренный шейдер matvec q8/q4/f32 (WG 64, uvec4/vec4-загрузки, слитный доступ к весам и x), host-буферы в кэшируемой системной RAM (HOST_CACHED, а не BAR/VRAM), логиты в том же command buffer — 150M full-GPU **508 ток/с** (CPU AVX2 — 195 ток/с)
- [x] Снят зашитый лимит контекста GPU 1024: `--gpu-full` теперь 8192 по умолчанию (до 32768 через `YINGMAO_CTX`), 23 теста на GPU проходят без ошибок
- [ ] Vulkan: дальнейшая оптимизация (fused-ядра, батчевый префилл на GPU, RoPE-таблица, attn/GLA)
- [x] батчевый префилл (CPU, dense): промпт за один проход по весам, q8-ядро на 4 токена (AVX2/AVX-512); 1B: 33–37 → **96–100 ток/с** (×2,8), 1B prefill vs seq — корреляция 1.000000, maxdiff 0.0
- [x] батчевый префилл MoE: роутер по всем токенам промпта, группировка токенов по экспертам, батчевые matvec на эксперта; Mur-1B MoE префилл 140 → **390–400 ток/с** (×2,8), prefill vs seq corr 1.000000, maxdiff 0.0
- [ ] MTP-спекулятивное декодирование (черновик MTP + батчевая проверка 2 токенов)
- [ ] поддержка GGUF/llama.cpp (архитектура `mur`): для NVIDIA/Intel/CPU и готового софта
- [ ] Mur-1B, MoE-вариант

## CPU-бэкенд
Движок умеет работать **без видеокарты**, выжимая максимум из процессора:
- пул потоков (`std::thread`, по умолчанию все ядра/потоки, `YINGMAO_THREADS` или `--threads N`);
- AVX2+FMA-ядра с проверкой возможностей CPU на лету (GCC/Clang; MSVC собирается с `/arch:AVX2`), иначе скалярный fallback;
- **AVX-512** ядра (AVX512F+BW+VL+DQ) — автоматически включаются на **AMD Zen 4 и Zen 5** (определяются как «AMD Zen 4/5»), а также на Intel с AVX-512;
  на Zen 4 512-битные операции двойные по внутренним микрооперациям, но путь всё равно быстрее/не хуже AVX2;
- **AVX512-VNNI** ядро (VPDPBUSD zmm, 2 блока q8 за инструкцию) — включено по умолчанию на Zen 4/5 и Intel SPR+; отключается `YINGMAO_VNNI=0`;
  если на какой-то плате захочется сравнить — `YINGMAO_ISA=avx2` принудительно включает AVX2-путь;
- **AVX-VNNI** 256-бит ядро — для Intel Alder Lake+ (i3-12100F и др.); на GEMV оказалось чуть медленнее float-ядра (память важнее),
  поэтому по умолчанию выключено, включается `YINGMAO_VNNI=1` (пригодится для батчевого префилла);
- для старых AMD (Zen 2/3 без AVX-512) — AVX2+FMA путь (как на i3), для совсем старых CPU — скалярный fallback;
- q8-веса больших матриц (блок 32) — в 4 раза меньше памяти и трафика, чем f32; `--f32` — полная точность;
- экспериментальные q4-веса (`--q4`, блок 32): быстрее, но заметно теряют точность (на 1B корреляция логитов 0.86 против 0.999 у q8) — для качества использовать q8/f32;
- параллельное внимание по головам, q8/q4-эмбеддинг/lm_head (tied), кэш cos/sin для RoPE;
- выбор ISA для тестов: `YINGMAO_ISA=scalar|avx2|vnni|avx512`.

Приоритет — **AMD**: «AMD GPU + AMD CPU» (Vulkan + AVX2/AVX-512 на Ryzen) и «AMD GPU + Intel CPU» (Vulkan + AVX2/FMA на Intel).
CPU-бэкенд общий для x86: на Intel работает так же быстро, а на Ryzen (особенно Zen 4/5 с AVX-512) — быстрее.

Замеры на i3-12100F (4 ядра/8 потоков, AVX2+FMA, 2 канала DDR4), без видеокарты:
| Модель | Режим | Потоки | Генерация |
|---|---|---|---|
| Mur-150M | q8 | 8 | **188–199 ток/с** |
| Mur-150M | q4 | 8 | 220 ток/с (эксперим.) |
| Mur-150M | f32 | 8 | 69 ток/с |
| Mur-1B | q8 | 8 | **35 ток/с** (префилл ~96–100 ток/с) |
| Mur-1B | q4 | 8 | 45 ток/с (эксперим.) |
| Mur-1B | f32 | 8 | 11 ток/с |

Сверка: f32-бэкенд с AVX2/потоками совпадает со старым эталоном (maxdiff 1,7e-5, корреляция 1.000000);
q8 на Mur-1B: корреляция логитов 0.9994, топ-1 и топ-5 токенов совпадают.
Апдейт 1B из обучающего чекпоинта: `python3 export_ckpt_to_murpack.py <ckpt_latest.pt> --model-dir /mnt/a/models/mur_1b_dense -o mur-1b.mur`
(по умолчанию f16; `--dtype q8` — сжатый файл в ~4 раза меньше: Mur-1B q8 = 1,16 ГБ вместо 2,07 ГБ, читается движком
**напрямую** без распаковки в f32 (загрузка 1B ~0,5 с вместо 4–5 с), MTP-тензоры `mtp.*` экспортируются автоматически;
`--no-mtp` — без них).

## Сборка и запуск (CPU)
```bash
cd engine
g++ -O3 -std=c++17 -pthread main.cpp -o yingmao
./yingmao -m ../mur-150m.mur -p "Привет, меня зовут" -n 32 --temp 0.8 --seed 42
./yingmao -m ../mur-1b-step2000.mur -p "Привет, меня зовут" -n 32 --threads 8     # 1B, q8, все потоки
./yingmao -m ../mur-1b-step2000.mur -p "Привет" -n 16 --f32 --threads 4            # точный f32-режим
```
(старая строка сборки с `-march=native` тоже работает; теперь она не обязательна — ISA выбирается в рантайме)
Windows (MSVC + CMake, или MinGW):
```bat
:: MSVC (Developer Command Prompt)
cmake -S engine -B build && cmake --build build --config Release
chcp 65001
build\Release\yingmao.exe -m mur-150m.mur -p "Привет, меня зовут" -n 32
:: MinGW
g++ -O3 -std=c++17 engine\main.cpp -o yingmao.exe
```
Рантайм использует только стандартную библиотеку C++17 (без POSIX/ROCm/CUDA), поэтому работает и на Windows, и на Linux.
Флаги: `-n` токенов, `--temp` температура, `--top-k`, `--seed`, `--greedy`, `--ids 1,2,3` (подать готовые id),
`--dump-logits file.bin` (логиты последнего токена промпта для сверки).
Скорость на CPU (i3-12100F, 8 потоков, q8): 150M ~199 ток/с, 1B ~35 ток/с; f32 — 69 и 11 ток/с.
