// HTTP-сервер «Теневой кот»: OpenAI-совместимый API (/v1/completions, /v1/chat/completions,
// /v1/models, /health), обычные и SSE-стриминговые ответы. Один поток, запросы последовательно.
#pragma once
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include "json.h"
#include "calc.h"
#include "model.h"
#include "tokenizer.h"
#include "webui.h"

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET ym_sock_t;
#define YM_CLOSESOCK closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int ym_sock_t;
#define YM_CLOSESOCK close
#define INVALID_SOCKET (-1)
#endif

namespace ym {

inline std::string json_escape(const std::string& s) {
    std::string o;
    o.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            case '\b': o += "\\b"; break;
            case '\f': o += "\\f"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", (unsigned)c);
                    o += buf;
                } else o.push_back((char)c);
        }
    }
    return o;
}

inline bool send_all(ym_sock_t fd, const char* data, size_t n) {
    size_t off = 0;
    while (off < n) {
#if defined(_WIN32)
        int k = send(fd, data + off, (int)(n - off), 0);
#else
        ssize_t k = send(fd, data + off, n - off, MSG_NOSIGNAL);
#endif
        if (k <= 0) return false;
        off += (size_t)k;
    }
    return true;
}
inline bool send_str(ym_sock_t fd, const std::string& s) { return send_all(fd, s.data(), s.size()); }

inline const char* status_text(int code) {
    switch (code) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        default: return "OK";
    }
}

struct HttpRequest {
    std::string method, path, body;
};

struct GenParams {
    int max_tokens = 64;
    float temp = 0.8f;
    float top_p = 1.0f;
    int top_k = 0;
    bool greedy = false;
    unsigned seed = 42;
};

// Сэмплер: temperature / top-k / top-p / greedy.
struct Sampler {
    std::mt19937 rng;
    explicit Sampler(unsigned seed) : rng(seed) {}
    int sample(const std::vector<float>& lg, const GenParams& p) {
        int V = (int)lg.size();
        if (p.greedy || p.temp <= 0.0f) {
            int best = 0;
            for (int i = 1; i < V; i++) if (lg[i] > lg[best]) best = i;
            return best;
        }
        std::vector<std::pair<float, int>> v(V);
        for (int i = 0; i < V; i++) v[i] = {lg[i], i};
        int K = V;
        if (p.top_k > 0 && p.top_k < V) {
            std::nth_element(v.begin(), v.begin() + p.top_k, v.end(),
                             [](const auto& a, const auto& b) { return a.first > b.first; });
            K = p.top_k;
        }
        std::sort(v.begin(), v.begin() + K, [](const auto& a, const auto& b) { return a.first > b.first; });
        float mx = v[0].first;
        std::vector<double> pr(K);
        double sum = 0.0;
        for (int i = 0; i < K; i++) {
            pr[i] = std::exp((v[i].first - mx) / p.temp);
            sum += pr[i];
        }
        if (p.top_p > 0.0f && p.top_p < 1.0f) {
            double acc = 0.0;
            int cutoff = K;
            for (int i = 0; i < K; i++) {
                acc += pr[i] / sum;
                if (acc >= p.top_p) { cutoff = i + 1; break; }
            }
            K = cutoff;
            sum = 0.0;
            for (int i = 0; i < K; i++) sum += pr[i];
        }
        std::uniform_real_distribution<double> u(0.0, 1.0);
        double r = u(rng) * sum, acc = 0.0;
        for (int i = 0; i < K; i++) {
            acc += pr[i];
            if (r <= acc) return v[i].second;
        }
        return v[0].second;
    }
};

struct Server {
    MurModel* model = nullptr;
    ByteBPETokenizer* tok = nullptr;
    std::string model_id = "mur";
    std::string backend = "cpu";
    std::string model_path;
    std::map<std::string, std::string> model_files;
    std::unique_ptr<MurPack> owned_mp;
    std::unique_ptr<MurModel> owned_model;
    std::unique_ptr<ByteBPETokenizer> owned_tok;
    std::mutex gen_mu;
    int ctx_setting = 0;  // 0 = из YINGMAO_CTX / 1024

    void scan_models() {
        namespace fs = std::filesystem;
        model_files.clear();
        if (model_path.empty()) return;
        std::error_code ec;
        fs::path mp = fs::absolute(model_path, ec).lexically_normal();
        if (ec) mp = fs::path(model_path);
        model_files[mp.stem().string()] = mp.string();
        std::vector<fs::path> dirs = {mp.parent_path(), mp.parent_path() / "models", mp.parent_path().parent_path()};
        for (const auto& d : dirs) {
            std::error_code e2;
            if (!fs::is_directory(d, e2)) continue;
            for (fs::directory_iterator it(d, e2), end; !e2 && it != end; it.increment(e2)) {
                std::error_code e3;
                if (!it->is_regular_file(e3)) continue;
                if (it->path().extension() != ".mur") continue;
                std::string st = it->path().stem().string();
                if (!model_files.count(st)) model_files[st] = it->path().string();
            }
        }
    }

    bool load_model(const std::string& name, std::string& err) {
        auto it = model_files.find(name);
        if (it == model_files.end()) { err = "модель не найдена: " + name; return false; }
        try {
            std::lock_guard<std::mutex> lk(gen_mu);
            auto mp = std::make_unique<MurPack>();
            mp->load(it->second);
            auto tk = std::make_unique<ByteBPETokenizer>();
            tk->init(mp->header.at("tokenizer"));
            auto md = std::make_unique<MurModel>();
            md->wbits = model ? model->wbits : 8;
            md->threads = model ? model->threads : 0;
            md->gpu = model ? model->gpu : false;
            md->gpu_full = model ? model->gpu_full : false;
            md->load(*mp);
            owned_model = std::move(md);
            owned_tok = std::move(tk);
            owned_mp = std::move(mp);
            model = owned_model.get();
            tok = owned_tok.get();
            model_id = name;
            std::string be = model->cpu.isa;
#if defined(YINGMAO_VULKAN)
            if (model->vk.ready()) be += std::string(" + vulkan:") + model->vk.name();
#endif
            backend = be;
            if (ctx_setting > max_ctx()) ctx_setting = max_ctx();
            return true;
        } catch (const std::exception& e) {
            err = e.what();
            return false;
        }
    }

    int ctx_limit() const {
        if (ctx_setting > 0) return ctx_setting;
        const char* e = std::getenv("YINGMAO_CTX");
        int v = e && *e ? std::atoi(e) : 0;
        return v > 0 ? v : 8192;
    }
    int max_ctx() const { return (model && model->gpu_full) ? 32768 : 131072; }

    bool wiki_capable() const {
        const char* e = std::getenv("YINGMAO_WIKI_CAPABLE");
        if (e && *e) return std::string(e) != "0";
        std::string s = model_id;
        for (auto& c : s) c = (char)std::tolower((unsigned char)c);
        return s.find("sft") != std::string::npos || s.find("kotik") != std::string::npos ||
               s.find("wiki") != std::string::npos;
    }

    std::string props_json() const {
        char pb[1200];
        std::snprintf(pb, sizeof(pb),
                      "{\"model_id\":\"%s\",\"model_path\":\"%s\",\"backend\":\"%s\",\"n_ctx\":%d,"
                      "\"max_ctx\":%d,\"vocab_size\":%d,\"hidden_size\":%d,\"num_layers\":%d,\"total_slots\":1,"
                      "\"wiki_capable\":%s,"
                      "\"default_generation_settings\":{\"n_ctx\":%d,\"params\":{\"temperature\":0.8,"
                      "\"top_p\":1.0,\"top_k\":0,\"seed\":42,\"max_tokens\":256}}}",
                      json_escape(model_id).c_str(), json_escape(model_id).c_str(), json_escape(backend).c_str(),
                      ctx_limit(), max_ctx(), (int)tok->vocab.size(), (int)model->cfg.hidden_size,
                      (int)model->cfg.num_hidden_layers, wiki_capable() ? "true" : "false", ctx_limit());
        return std::string(pb);
    }

    std::string model_desc() const {
        char buf[512];
        std::snprintf(buf, sizeof(buf),
                      "{\"id\":\"%s\",\"object\":\"model\",\"created\":%lld,\"owned_by\":\"librenox\","
                      "\"backend\":\"%s\",\"context_length\":%d}",
                      json_escape(model_id).c_str(), (long long)1700000000, json_escape(backend).c_str(),
                      ctx_limit());
        return buf;
    }

    // Полный проход генерации с опциональным стримингом (SSE).
    void generate(const std::string& prompt, const GenParams& p, bool stream, ym_sock_t fd,
                  const std::string& obj, const std::string& id, bool chat) {
        std::lock_guard<std::mutex> lk(gen_mu);
        auto t0 = std::chrono::steady_clock::now();
        bool chat_mode = chat || prompt.find("<|im_start|>") != std::string::npos;
        std::vector<int> ids = tok->encode_with_special(prompt, chat ? false : true);
        int im_end = -1;
        { auto it = tok->special.find("<|im_end|>"); if (it != tok->special.end()) im_end = it->second; }
        std::vector<int> prompt_ids = ids;
        MurState st = model->new_state();
        std::vector<float> hidden(model->cfg.hidden_size), logits;
        int ctx = ctx_limit();
        if ((int)ids.size() >= ctx) {
            // оставляем хвост контекста
            ids.erase(ids.begin(), ids.end() - (ctx - 1));
            st = model->new_state();
        }
#if defined(YINGMAO_VULKAN)
        bool gpu_direct = model->gpu_full && model->vk.ready() && !model->cfg.is_moe;
#else
        bool gpu_direct = false;
#endif
        if (ids.size() > 1 && !gpu_direct) {
            // чанковый префилл: не держим буферы на весь промпт
            const size_t PCHUNK = 512;
            for (size_t off = 0; off < ids.size(); off += PCHUNK) {
                size_t n = std::min(PCHUNK, ids.size() - off);
                std::vector<int> part(ids.begin() + off, ids.begin() + off + n);
                model->forward_prefill(part, st, hidden.data());
            }
        } else {
            for (int idt : ids) model->forward_token(idt, st, gpu_direct ? nullptr : hidden.data());
        }
        auto t_mid = std::chrono::steady_clock::now();
        model->logits_from_hidden(gpu_direct ? nullptr : hidden.data(), logits);
        Sampler smp(p.seed);
        std::vector<int> out;
        int next = smp.sample(logits, p);
        std::string sent;
        int finish = 0;  // 0 = length, 1 = stop(eos)
        std::vector<std::string> pieces;
        for (int i = 0; i < p.max_tokens; i++) {
            if (next == tok->eos || (chat_mode && im_end >= 0 && next == im_end)) { finish = 1; break; }
            out.push_back(next);
            if ((int)ids.size() + 1 >= ctx) break;
            if (stream) {
                std::string full = tok->decode(out, true);
                if (full.size() > sent.size()) {
                    std::string delta = full.substr(sent.size());
                    sent = full;
                    std::string chunk = "data: {\"id\":\"" + json_escape(id) + "\",\"object\":\"" + obj +
                                        "\",\"created\":0,\"model\":\"" + json_escape(model_id) + "\",\"choices\":[{\"index\":0,";
                    if (chat) chunk += "\"delta\":{\"content\":\"" + json_escape(delta) + "\"},";
                    else chunk += "\"text\":\"" + json_escape(delta) + "\",";
                    chunk += "\"finish_reason\":null}]}\n\n";
                    if (!send_str(fd, chunk)) { finish = 1; break; }
                }
            }
            if (i + 1 == p.max_tokens) break;
            model->forward_token(next, st, gpu_direct ? nullptr : hidden.data());
            model->logits_from_hidden(gpu_direct ? nullptr : hidden.data(), logits);
            next = smp.sample(logits, p);
        }
        if (out.empty() || out.back() != tok->eos) { /* finish остаётся 0 */ }
        auto t1 = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(t1 - t0).count();
        double pre_s = std::chrono::duration<double>(t_mid - t0).count();
        double dec_s = std::chrono::duration<double>(t1 - t_mid).count();
        int n_out = (int)out.size();
        double pps = n_out > 0 ? (double)n_out / std::max(dec_s, 1e-9) : 0.0;
        double prps = (double)(int)prompt_ids.size() / std::max(pre_s, 1e-9);
        int n_prompt = (int)prompt_ids.size();
        std::string text = stream ? sent : ym::calc_apply(tok->decode(out, true));
        if (!stream) {
            std::string da = ym::calc_date_answer(prompt);
            if (!da.empty()) text = da;
            else { std::string ch = ym::calc_hint_for(prompt); if (!ch.empty()) text = ch + "."; }
        }
        std::string fr = finish == 1 ? "stop" : "length";
        if (stream) {
            std::string done_id = "chatcmpl-" + std::to_string((long long)(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::string chunk = "data: {\"id\":\"" + done_id + "\",\"object\":\"" + obj + "\",\"created\":0,\"model\":\"" +
                                json_escape(model_id) + "\",\"choices\":[{\"index\":0,";
            if (chat) chunk += "\"delta\":{},";
            else chunk += "\"text\":\"\",";
            chunk += "\"finish_reason\":\"" + fr + "\"}]";
            {
                char tb[320];
                std::snprintf(tb, sizeof(tb),
                              ",\"usage\":{\"prompt_tokens\":%d,\"completion_tokens\":%d,\"total_tokens\":%d},"
                              "\"timings\":{\"predicted_per_second\":%.2f,\"prompt_per_second\":%.2f,\"elapsed_s\":%.3f,"
                              "\"prompt_n\":%d,\"predicted_n\":%d}\n\n",
                              n_prompt, n_out, n_prompt + n_out, pps, prps, elapsed, n_prompt, n_out);
                chunk += tb;
            }
            send_str(fd, chunk);
            send_str(fd, "data: [DONE]\n\n");
        } else {
            std::string cid = "chatcmpl-" + std::to_string((long long)(std::chrono::steady_clock::now().time_since_epoch().count()));
            std::string j = "{\"id\":\"" + json_escape(cid) + "\",\"object\":\"" + obj + "\",\"created\":0,\"model\":\"" +
                            json_escape(model_id) + "\",\"choices\":[{\"index\":0,";
            if (chat) j += "\"message\":{\"role\":\"assistant\",\"content\":\"" + json_escape(text) + "\"}";
            else j += "\"text\":\"" + json_escape(text) + "\"";
            char ub[256];
            std::snprintf(ub, sizeof(ub),
                          ",\"finish_reason\":\"%s\"}],\"usage\":{\"prompt_tokens\":%d,\"completion_tokens\":%d,\"total_tokens\":%d},"
                          "\"timings\":{\"predicted_per_second\":%.2f,\"prompt_per_second\":%.2f,\"elapsed_s\":%.3f}}",
                          fr.c_str(), n_prompt, n_out, n_prompt + n_out, pps, prps, elapsed);
            j += ub;
            std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json; charset=utf-8\r\n"
                               "Access-Control-Allow-Origin: *\r\nContent-Length: " +
                               std::to_string(j.size()) + "\r\nConnection: close\r\n\r\n" + j;
            send_str(fd, resp);
        }
        std::fprintf(stderr, "[HTTP] %s: prompt %d, out %d, %.2f с (%.1f ток/с)\n", obj.c_str(), n_prompt, n_out,
                     elapsed, n_out / std::max(elapsed, 1e-9));
    }

    static bool read_request(ym_sock_t fd, HttpRequest& req) {
        std::string buf;
        char tmp[4096];
        size_t hdr_end = std::string::npos;
        while ((hdr_end = buf.find("\r\n\r\n")) == std::string::npos) {
            ssize_t k = recv(fd, tmp, sizeof(tmp), 0);
            if (k <= 0) return false;
            buf.append(tmp, (size_t)k);
            if (buf.size() > 65536) return false;
        }
        std::string head = buf.substr(0, hdr_end);
        size_t sp1 = head.find(' '), sp2 = head.find(' ', sp1 + 1);
        if (sp1 == std::string::npos || sp2 == std::string::npos) return false;
        req.method = head.substr(0, sp1);
        std::string target = head.substr(sp1 + 1, sp2 - sp1 - 1);
        size_t qm = target.find('?');
        req.path = qm == std::string::npos ? target : target.substr(0, qm);
        size_t content_length = 0;
        std::string lower = head;
        for (auto& c : lower) c = (char)std::tolower((unsigned char)c);
        size_t cl = lower.find("content-length:");
        if (cl != std::string::npos) {
            size_t e = lower.find("\r\n", cl);
            content_length = (size_t)std::strtoull(head.c_str() + cl + 15, nullptr, 10);
            (void)e;
        }
        if (content_length > 16 * 1024 * 1024) return false;
        req.body = buf.substr(hdr_end + 4);
        while (req.body.size() < content_length) {
            ssize_t k = recv(fd, tmp, sizeof(tmp), 0);
            if (k <= 0) break;
            req.body.append(tmp, (size_t)k);
        }
        if (req.body.size() > content_length) req.body.resize(content_length);
        return true;
    }

    static void send_json(ym_sock_t fd, int code, const std::string& body) {
        std::string resp = "HTTP/1.1 " + std::to_string(code) + " " + status_text(code) +
                           "\r\nContent-Type: application/json; charset=utf-8\r\n"
                           "Access-Control-Allow-Origin: *\r\nContent-Length: " +
                           std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
        send_str(fd, resp);
    }

    void handle(ym_sock_t fd) {
        HttpRequest req;
        if (!read_request(fd, req)) return;
        if (req.method == "OPTIONS") {
            std::string r = "HTTP/1.1 204 No Content\r\nAccess-Control-Allow-Origin: *\r\n"
                            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                            "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
                            "Content-Length: 0\r\nConnection: close\r\n\r\n";
            send_str(fd, r);
            return;
        }
        if (req.method == "GET" && (req.path == "/health" || req.path == "/v1/health")) {
            send_json(fd, 200, "{\"status\":\"ok\",\"model\":\"" + json_escape(model_id) + "\",\"backend\":\"" +
                                   json_escape(backend) + "\"}");
            return;
        }
        if (req.method == "GET" && (req.path == "/" || req.path == "/index.html")) {
            std::string html = YM_WEBUI_HTML;
            std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                               "Cache-Control: no-store\r\nContent-Length: " +
                               std::to_string(html.size()) + "\r\nConnection: close\r\n\r\n" + html;
            send_str(fd, resp);
            return;
        }
        if (req.method == "GET" && req.path == "/favicon.ico") {
            std::string r = "HTTP/1.1 204 No Content\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            send_str(fd, r);
            return;
        }
        if (req.method == "GET" && req.path == "/props") {
            send_json(fd, 200, props_json());
            return;
        }
        if (req.method == "POST" && req.path == "/props") {
            JVal body;
            try {
                body = parse_json(req.body);
            } catch (const std::exception& e) {
                send_json(fd, 400, "{\"error\":{\"message\":\"" + json_escape(e.what()) + "\",\"type\":\"invalid_request_error\"}}");
                return;
            }
            int n = 0;
            if (body.has("n_ctx")) n = (int)body.at("n_ctx").i();
            else if (body.has("context_length")) n = (int)body.at("context_length").i();
            if (n < 256) n = 256;
            if (n > max_ctx()) n = max_ctx();
            ctx_setting = n;
            std::fprintf(stderr, "[HTTP] контекст: %d токенов\n", ctx_setting);
            send_json(fd, 200, props_json());
            return;
        }
        if (req.method == "POST" && req.path == "/tokenize") {
            JVal body;
            try {
                body = parse_json(req.body);
            } catch (const std::exception& e) {
                send_json(fd, 400, "{\"error\":{\"message\":\"" + json_escape(e.what()) + "\",\"type\":\"invalid_request_error\"}}");
                return;
            }
            std::string content;
            const JVal* c = body.get("content");
            if (c && c->type == JVal::STR) content = c->s();
            std::vector<int> ids = tok->encode_with_special(content, false);
            std::string j = "{\"tokens\":[";
            for (size_t i = 0; i < ids.size(); i++) {
                if (i) j += ",";
                j += std::to_string(ids[i]);
            }
            j += "]}";
            send_json(fd, 200, j);
            return;
        }
        if (req.method == "GET" && req.path == "/v1/models") {
            if (model_files.empty()) {
                send_json(fd, 200, "{\"object\":\"list\",\"data\":[" + model_desc() + "]}");
                return;
            }
            std::string j = "{\"object\":\"list\",\"data\":[";
            bool first = true;
            for (const auto& kv : model_files) {
                if (!first) j += ",";
                first = false;
                bool cur = (kv.first == model_id);
                j += "{\"id\":\"" + json_escape(kv.first) + "\",\"object\":\"model\",\"created\":1700000000,"
                     "\"owned_by\":\"librenox\",\"loaded\":" + std::string(cur ? "true" : "false");
                if (cur) {
                    j += ",\"backend\":\"" + json_escape(backend) + "\",\"context_length\":" + std::to_string(ctx_limit());
                }
                j += "}";
            }
            j += "]}";
            send_json(fd, 200, j);
            return;
        }
        if (req.method == "POST" && (req.path == "/v1/models/load" || req.path == "/models/load")) {
            JVal body;
            try {
                body = parse_json(req.body);
            } catch (const std::exception& e) {
                send_json(fd, 400, "{\"error\":{\"message\":\"" + json_escape(e.what()) + "\",\"type\":\"invalid_request_error\"}}");
                return;
            }
            std::string want;
            if (body.has("model")) want = body.at("model").s();
            else if (body.has("name")) want = body.at("name").s();
            std::string err;
            auto tl0 = std::chrono::steady_clock::now();
            std::fprintf(stderr, "[HTTP] загрузка модели %s...\n", want.c_str());
            if (!load_model(want, err)) {
                send_json(fd, 404, "{\"error\":{\"message\":\"" + json_escape(err) + "\",\"type\":\"invalid_request_error\"}}");
                return;
            }
            double ls = std::chrono::duration<double>(std::chrono::steady_clock::now() - tl0).count();
            std::fprintf(stderr, "[HTTP] модель переключена: %s (%.2f с)\n", model_id.c_str(), ls);
            char rb[256];
            std::snprintf(rb, sizeof(rb), "{\"status\":\"ok\",\"model\":\"%s\",\"load_s\":%.2f}", json_escape(model_id).c_str(), ls);
            send_json(fd, 200, rb);
            return;
        }
        if (req.method == "POST" && req.path == "/v1/calc") {
            std::string expr;
            try {
                JVal body = parse_json(req.body);
                if (body.has("expr")) expr = body.at("expr").s();
                else if (body.has("expression")) expr = body.at("expression").s();
            } catch (...) {}
            std::string val;
            std::string res = ym::calc_eval(expr, &val);
            if (res.empty()) send_json(fd, 400, "{\"error\":{\"message\":\"invalid expression\",\"type\":\"invalid_request_error\"}}");
            else send_json(fd, 200, "{\"expr\":\"" + json_escape(expr) + "\",\"value\":\"" + json_escape(val) + "\"}");
            return;
        }
        if (req.method == "POST" && (req.path == "/v1/completions" || req.path == "/v1/chat/completions")) {
            bool chat = req.path == "/v1/chat/completions";
            JVal body;
            try {
                body = parse_json(req.body);
            } catch (const std::exception& e) {
                send_json(fd, 400, "{\"error\":{\"message\":\"" + json_escape(e.what()) + "\",\"type\":\"invalid_request_error\"}}");
                return;
            }
            std::string prompt, last_user;
            if (chat) {
                const JVal* msgs = body.get("messages");
                if (!msgs || msgs->type != JVal::ARR) {
                    send_json(fd, 400, "{\"error\":{\"message\":\"messages: нужен массив\",\"type\":\"invalid_request_error\"}}");
                    return;
                }
                for (const auto& m : msgs->arr) {
                    std::string role = m.has("role") ? m.at("role").s() : "user";
                    std::string content;
                    const JVal* c = m.get("content");
                    if (c && c->type == JVal::STR) content = c->s();
                    else if (c && c->type == JVal::ARR) {
                        for (const auto& part : c->arr)
                            if (part.has("text")) content += part.at("text").s();
                    }
                    if (role == "user") last_user = content;
                    prompt += "<|im_start|>" + role + "\n" + content + "<|im_end|>\n";
                }
                {
                    std::string hint = ym::calc_hint_for(last_user);
                    if (!hint.empty()) prompt += "<|im_start|>system\nКалькулятор: " + hint + ".<|im_end|>\n";
                    prompt += "<|im_start|>system\nСегодня: " + ym::calc_today_str() + ".<|im_end|>\n";
                }
                prompt += "<|im_start|>assistant\n";
            } else {
                const JVal* pr = body.get("prompt");
                if (!pr) {
                    send_json(fd, 400, "{\"error\":{\"message\":\"prompt: обязателен\",\"type\":\"invalid_request_error\"}}");
                    return;
                }
                if (pr->type == JVal::STR) prompt = pr->s();
                else if (pr->type == JVal::ARR && !pr->arr.empty()) prompt = pr->arr[0].s();
                std::string hint = ym::calc_hint_for(prompt);
                if (!hint.empty()) prompt += "\nКалькулятор: " + hint + "\n";
                prompt += "\nСегодня: " + ym::calc_today_str() + ".\n";
            }
            GenParams p;
            if (body.has("max_tokens")) p.max_tokens = (int)body.at("max_tokens").i();
            else if (body.has("max_completion_tokens")) p.max_tokens = (int)body.at("max_completion_tokens").i();
            if (body.has("temperature")) p.temp = (float)body.at("temperature").d();
            if (body.has("top_p")) p.top_p = (float)body.at("top_p").d();
            if (body.has("top_k")) p.top_k = (int)body.at("top_k").i();
            if (body.has("seed")) p.seed = (unsigned)body.at("seed").i();
            if (p.max_tokens < 1) p.max_tokens = 1;
            if (p.max_tokens > 4096) p.max_tokens = 4096;
            bool stream = body.has("stream") && body.at("stream").b;
            std::string id = "cmpl-" + std::to_string((long long)(std::chrono::steady_clock::now().time_since_epoch().count()));
            if (stream) {
                std::string hdr = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\n"
                                  "Cache-Control: no-cache\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n";
                send_str(fd, hdr);
            }
            try {
                // chat: объект ответа chat.completion.chunk при стриме, chat.completion без стрима
                generate(prompt, p, stream, fd,
                         chat ? (stream ? "chat.completion.chunk" : "chat.completion") : "text_completion", id, chat);
            } catch (const std::exception& e) {
                if (!stream)
                    send_json(fd, 500, "{\"error\":{\"message\":\"" + json_escape(e.what()) + "\",\"type\":\"server_error\"}}");
                std::fprintf(stderr, "[HTTP] ошибка: %s\n", e.what());
            }
            return;
        }
        send_json(fd, 404, "{\"error\":{\"message\":\"not found\",\"type\":\"invalid_request_error\"}}");
    }

    std::atomic<bool> running{false};
    void serve(int port) {
#if defined(_WIN32)
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
        ym_sock_t ls = socket(AF_INET, SOCK_STREAM, 0);
        if (ls == INVALID_SOCKET) throw std::runtime_error("socket()");
        int yes = 1;
        setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, (const char*)&yes, sizeof(yes));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons((uint16_t)port);
        if (bind(ls, (sockaddr*)&addr, sizeof(addr)) != 0) {
            YM_CLOSESOCK(ls);
            throw std::runtime_error("bind(" + std::to_string(port) + ") не удался");
        }
        if (listen(ls, 16) != 0) {
            YM_CLOSESOCK(ls);
            throw std::runtime_error("listen()");
        }
        scan_models();
        running = true;
        std::fprintf(stderr, "[HTTP] слушаю http://0.0.0.0:%d  (/ — веб-чат; /v1/models, /v1/completions, /v1/chat/completions, /health)\n", port);
        std::fprintf(stderr, "[HTTP] моделей найдено: %zu\n", model_files.size());
        while (running) {
            sockaddr_in cli{};
#if defined(_WIN32)
            int clen = sizeof(cli);
#else
            socklen_t clen = sizeof(cli);
#endif
            ym_sock_t fd = accept(ls, (sockaddr*)&cli, &clen);
            if (fd == INVALID_SOCKET) continue;
            handle(fd);
            YM_CLOSESOCK(fd);
        }
        YM_CLOSESOCK(ls);
#if defined(_WIN32)
        WSACleanup();
#endif
    }
};

}  // namespace ym
