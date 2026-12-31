// Теневой кот (Yingmao) — MVP-рантайм MurPack (.mur) на CPU.
// Сборка: g++ -O3 -march=native -std=c++17 main.cpp -o yingmao
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "model.h"
#include "murpack.h"
#include "tokenizer.h"
#include "server.h"
#include "calc.h"

static std::vector<int> parse_ids(const std::string& s) {
    std::vector<int> out;
    size_t i = 0;
    while (i < s.size()) {
        size_t j = s.find(',', i);
        if (j == std::string::npos) j = s.size();
        if (j > i) out.push_back(std::stoi(s.substr(i, j - i)));
        i = j + 1;
    }
    return out;
}

int main(int argc, char** argv) {
    std::string model_path, prompt, dump_logits, ids_str, trace_dir;
    int n_tokens = 32, top_k = 0;
    float temp = 0.8f;
    unsigned seed = 42;
    bool greedy = false;
    int qmode = 8;  // 8 = q8, 4 = q4, 0 = f32
    int threads = 0;
    bool gpu = false, gpu_full = false;
    int serve_port = 0;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "нет аргумента для %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "-m" || a == "--model") model_path = next();
        else if (a == "-p" || a == "--prompt") prompt = next();
        else if (a == "-n" || a == "--tokens") n_tokens = std::stoi(next());
        else if (a == "--temp") temp = std::stof(next());
        else if (a == "--top-k") top_k = std::stoi(next());
        else if (a == "--seed") seed = (unsigned)std::stoul(next());
        else if (a == "--greedy") greedy = true;
        else if (a == "--ids") ids_str = next();
        else if (a == "--dump-logits") dump_logits = next();
        else if (a == "--trace") trace_dir = next();
        else if (a == "--f32") qmode = 0;
        else if (a == "--q8") qmode = 8;
        else if (a == "--q4") qmode = 4;
        else if (a == "--threads") threads = std::stoi(next());
        else if (a == "--gpu") gpu = true;
        else if (a == "--gpu-full") { gpu = true; gpu_full = true; }
        else if (a == "--serve") serve_port = std::stoi(next());
        else if (a == "-h" || a == "--help") {
            std::printf("Использование: yingmao -m model.mur [-p \"промпт\"] [-n 32] [--temp 0.8] [--top-k 0]\n"
                        "                [--seed 42] [--greedy] [--ids 1,2,3] [--dump-logits file.bin]\n"
                        "                [--threads N] [--gpu|--gpu-full] [--q8|--q4|--f32] [--serve PORT]\n"
                        "                (по умолчанию q8, CPU; --gpu = Vulkan-бэкенд; --serve = OpenAI-совместимый HTTP API)\n");
            return 0;
        } else { std::fprintf(stderr, "неизвестный аргумент: %s\n", a.c_str()); return 2; }
    }
    if (model_path.empty()) { std::fprintf(stderr, "укажи -m model.mur\n"); return 2; }

    try {
        auto t0 = std::chrono::steady_clock::now();
        MurPack mp;
        mp.load(model_path);
        ByteBPETokenizer tok;
        tok.init(mp.header.at("tokenizer"));
        MurModel model;
        model.wbits = qmode;
        model.threads = threads;
        model.gpu = gpu;
        model.gpu_full = gpu_full;
        model.load(mp);
        auto t1 = std::chrono::steady_clock::now();
        double load_s = std::chrono::duration<double>(t1 - t0).count();
        std::printf("[загрузка] %.1f Мс, слоёв %d, vocab %d, токенов/merges %d/%d\n", (double)mp.data_size() / 1e6,
                    model.cfg.num_hidden_layers, model.cfg.vocab_size, (int)tok.vocab.size(), (int)tok.merges.size());
        const char* wname = qmode == 8 ? "q8 (блок 32)" : (qmode == 4 ? "q4 (блок 32)" : "f32");
        {
            std::string cpu_desc;
            if (!model.cpu.vendor.empty()) cpu_desc += model.cpu.vendor;
            if (!model.cpu.gen.empty()) cpu_desc += " " + model.cpu.gen;
            if (!cpu_desc.empty()) cpu_desc += " | ";
            cpu_desc += model.cpu.isa;
            std::fprintf(stderr, "[CPU] %s, потоков %d, веса %s\n", cpu_desc.c_str(), model.cpu.threads, wname);
#if defined(YINGMAO_VULKAN)
            if (model.vk.ready()) std::fprintf(stderr, "[GPU] Vulkan: %s%s\n", model.vk.name().c_str(), gpu_full ? " (full-GPU проход)" : " (гибрид)");
#endif
        }
        std::fprintf(stderr, "[загрузка] %.2f с\n", load_s);

        if (serve_port > 0) {
            ym::Server srv;
            srv.model = &model;
            srv.tok = &tok;
            srv.model_path = model_path;
            std::string base = model_path;
            size_t sl = base.find_last_of("/\\");
            if (sl != std::string::npos) base = base.substr(sl + 1);
            if (base.size() > 4 && base.substr(base.size() - 4) == ".mur") base.resize(base.size() - 4);
            srv.model_id = base;
            std::string be = model.cpu.isa;
#if defined(YINGMAO_VULKAN)
            if (model.vk.ready()) be += std::string(" + vulkan:") + model.vk.name();
#endif
            srv.backend = be;
            srv.serve(serve_port);
            return 0;
        }

        {
            std::string hint = ym::calc_hint_for(prompt);
            std::string sys;
            if (!hint.empty()) sys += "<|im_start|>system\nКалькулятор: " + hint + ".<|im_end|>\n";
            sys += "<|im_start|>system\nСегодня: " + ym::calc_today_str() + ".<|im_end|>\n";
            const std::string atag = "<|im_start|>assistant\n";
            size_t ap = prompt.rfind(atag);
            if (ap != std::string::npos) prompt.insert(ap, sys);
            else prompt += "\n" + sys;
        }
        std::vector<int> ids;
        if (!ids_str.empty()) ids = parse_ids(ids_str);
        else ids = tok.encode(prompt, true);
        std::vector<int> prompt_ids = ids;

        Trace tr;
        if (!trace_dir.empty()) model.trace = &tr;
        MurState st = model.new_state();
        std::vector<float> hidden(model.cfg.hidden_size), logits;
#if defined(YINGMAO_VULKAN)
        bool gpu_direct = model.gpu_full && model.vk.ready() && !model.cfg.is_moe;
#else
        bool gpu_direct = false;
#endif
        auto tp0 = std::chrono::steady_clock::now();
        if (prompt_ids.size() > 1 && trace_dir.empty() && !model.gpu_full) {
            // батчевый префилл: промпт за один проход по весам (CPU-ядра, 4 токена за раз)
            model.forward_prefill(prompt_ids, st, hidden.data());
        } else {
            for (size_t k = 0; k < prompt_ids.size(); k++) {
                model.forward_token(prompt_ids[k], st, gpu_direct ? nullptr : hidden.data());
            }
        }
        model.trace = nullptr;
        if (!trace_dir.empty()) {
            for (size_t k = 0; k < tr.size(); k++) {
                std::string fn = trace_dir + "/h" + std::to_string(k) + ".bin";
                std::ofstream f(fn, std::ios::binary);
                f.write((const char*)tr[k].data(), (std::streamsize)tr[k].size() * 4);
            }
            std::fprintf(stderr, "[trace] %zu состояний\n", tr.size());
        }
        model.logits_from_hidden(gpu_direct ? nullptr : hidden.data(), logits);
        auto tp1 = std::chrono::steady_clock::now();
        double pre_s = std::chrono::duration<double>(tp1 - tp0).count();
        std::fprintf(stderr, "[префилл] %zu токенов за %.2f с (%.1f ток/с)\n", prompt_ids.size(), pre_s,
                     prompt_ids.size() / std::max(pre_s, 1e-9));

        if (!dump_logits.empty()) {
            std::ofstream f(dump_logits, std::ios::binary);
            f.write((const char*)logits.data(), (std::streamsize)logits.size() * 4);
            std::fprintf(stderr, "[dump] логиты %zu f32 -> %s\n", logits.size(), dump_logits.c_str());
        }

        std::mt19937 rng(seed);
        auto sample = [&](const std::vector<float>& lg) -> int {
            int V = (int)lg.size();
            if (greedy || temp <= 0.0f) {
                int best = 0;
                for (int i = 1; i < V; i++) if (lg[i] > lg[best]) best = i;
                return best;
            }
            std::vector<std::pair<float, int>> v(V);
            for (int i = 0; i < V; i++) v[i] = {lg[i], i};
            int K = V;
            if (top_k > 0 && top_k < V) {
                std::nth_element(v.begin(), v.begin() + top_k, v.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
                K = top_k;
            }
            float mx = -1e30f;
            for (int i = 0; i < K; i++) mx = std::max(mx, v[i].first);
            std::vector<double> p(K);
            double sum = 0.0;
            for (int i = 0; i < K; i++) { p[i] = std::exp((v[i].first - mx) / temp); sum += p[i]; }
            std::uniform_real_distribution<double> u(0.0, 1.0);
            double r = u(rng) * sum, acc = 0.0;
            for (int i = 0; i < K; i++) { acc += p[i]; if (r <= acc) return v[i].second; }
            return v[0].second;
        };

        std::vector<int> out;
        int next_tok = sample(logits);
        auto td0 = std::chrono::steady_clock::now();
        int generated = 0;
        for (int i = 0; i < n_tokens; i++) {
            if (next_tok == tok.eos) break;
            out.push_back(next_tok);
            ids.push_back(next_tok);
            generated++;
            if (i + 1 == n_tokens) break;
            static const bool prof = std::getenv("YM_PROF") != nullptr;
            static double t_fwd = 0, t_log = 0, t_smp = 0;
            auto q0 = std::chrono::steady_clock::now();
            model.forward_token(next_tok, st, gpu_direct ? nullptr : hidden.data());
            auto q1 = std::chrono::steady_clock::now();
            model.logits_from_hidden(gpu_direct ? nullptr : hidden.data(), logits);
            auto q2 = std::chrono::steady_clock::now();
            next_tok = sample(logits);
            auto q3 = std::chrono::steady_clock::now();
            if (prof) {
                t_fwd += std::chrono::duration<double>(q1 - q0).count();
                t_log += std::chrono::duration<double>(q2 - q1).count();
                t_smp += std::chrono::duration<double>(q3 - q2).count();
                if (i + 1 == n_tokens || i % 64 == 63)
                    std::fprintf(stderr, "[prof] шаг %d: fwd %.2f мс, logits %.2f мс, sample %.2f мс\n", i + 1,
                                 t_fwd / (i + 1) * 1000, t_log / (i + 1) * 1000, t_smp / (i + 1) * 1000);
            }
        }
        auto td1 = std::chrono::steady_clock::now();
        double dec_s = std::chrono::duration<double>(td1 - td0).count();
        std::fprintf(stderr, "[генерация] %d токенов за %.2f с (%.2f ток/с, %.0f мс/ток)\n", generated, dec_s,
                     generated / std::max(dec_s, 1e-9), dec_s / std::max(generated, 1) * 1000.0);

        std::string text = ym::calc_apply(tok.decode(out, true));
        { std::string da = ym::calc_date_answer(prompt); if (!da.empty()) text = da; }
        std::printf("промпт: %s\nтокены промпта: ", prompt.c_str());
        for (int id : prompt_ids) std::printf("%d ", id);
        std::printf("\n---\n%s\n", text.c_str());
        if (!dump_logits.empty()) {
            // сохраняем id промпта рядом для сверки
            std::string fn = dump_logits + ".ids";
            std::ofstream f(fn);
            for (size_t k = 0; k < prompt_ids.size(); k++) f << prompt_ids[k] << (k + 1 < prompt_ids.size() ? " " : "\n");
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "ошибка: %s\n", e.what());
        return 1;
    }
    return 0;
}
