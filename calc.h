// Калькулятор Yingmao: безопасный вычислитель арифметических выражений + обработка тега <calc>...</calc>.
// Без eval, без доступа к системе: только числа, + - * / % ^ ( ), функции.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace ym {

struct CalcParser {
    const std::string& s;
    size_t i = 0;
    bool ok = true;
    explicit CalcParser(const std::string& str) : s(str) {}

    void skip() { while (i < s.size() && std::isspace((unsigned char)s[i])) i++; }
    bool eat(char c) { skip(); if (i < s.size() && s[i] == c) { i++; return true; } return false; }

    double parse() {
        double v = expr();
        skip();
        if (i != s.size()) ok = false;
        return v;
    }
    double expr() {
        double v = term();
        while (true) {
            skip();
            if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
                char op = s[i++]; double r = term();
                v = op == '+' ? v + r : v - r;
            } else break;
        }
        return v;
    }
    double term() {
        double v = power();
        while (true) {
            skip();
            if (i < s.size() && (s[i] == '*' || s[i] == '/' || s[i] == '%')) {
                char op = s[i++]; double r = power();
                if (op == '*') v *= r;
                else if (op == '/') { if (std::fabs(r) < 1e-15) { ok = false; return 0; } v /= r; }
                else { if (std::fabs(r) < 1e-15) { ok = false; return 0; } v = std::fmod(v, r); }
            } else break;
        }
        return v;
    }
    double power() {
        double v = unary();
        skip();
        if (i < s.size() && s[i] == '^') { i++; double r = power(); v = std::pow(v, r); }
        return v;
    }
    double unary() {
        skip();
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) { char op = s[i++]; double v = unary(); return op == '-' ? -v : v; }
        return primary();
    }
    double primary() {
        skip();
        if (i >= s.size()) { ok = false; return 0; }
        if (s[i] == '(') { i++; double v = expr(); if (!eat(')')) ok = false; return v; }
        if (std::isalpha((unsigned char)s[i])) {
            size_t st = i;
            while (i < s.size() && (std::isalpha((unsigned char)s[i]) || std::isdigit((unsigned char)s[i]))) i++;
            std::string name = s.substr(st, i - st);
            for (auto& c : name) c = (char)std::tolower((unsigned char)c);
            if (name == "pi") return 3.14159265358979323846;
            if (name == "e") return 2.71828182845904523536;
            if (name == "sqrt") { double v = primary(); if (v < 0) { ok = false; return 0; } return std::sqrt(v); }
            if (name == "abs") return std::fabs(primary());
            if (name == "round") return std::round(primary());
            if (name == "floor") return std::floor(primary());
            if (name == "ceil") return std::ceil(primary());
            if (name == "sin") return std::sin(primary());
            if (name == "cos") return std::cos(primary());
            if (name == "tan") return std::tan(primary());
            if (name == "ln") { double v = primary(); if (v <= 0) { ok = false; return 0; } return std::log(v); }
            if (name == "log") { double v = primary(); if (v <= 0) { ok = false; return 0; } return std::log10(v); }
            // проценты вроде "10%" обрабатываются в term как остаток; неизвестное имя — ошибка
            ok = false; return 0;
        }
        size_t st = i;
        bool dot = false;
        while (i < s.size() && (std::isdigit((unsigned char)s[i]) || (s[i] == '.' || s[i] == ','))) {
            if (s[i] == '.' || s[i] == ',') { if (dot) break; dot = true; i++; } else i++;
        }
        if (i == st) { ok = false; return 0; }
        std::string num = s.substr(st, i - st);
        std::replace(num.begin(), num.end(), ',', '.');
        return std::strtod(num.c_str(), nullptr);
    }
};

inline std::string calc_format(double v) {
    if (!std::isfinite(v)) return "ошибка";
    double r = std::round(v);
    char buf[64];
    if (std::fabs(v - r) < 1e-9 && std::fabs(v) < 1e15) {
        std::snprintf(buf, sizeof(buf), "%.0f", r);
        return buf;
    }
    std::snprintf(buf, sizeof(buf), "%.6g", v);
    return buf;
}

// Возвращает "выражение = результат" или пустую строку при ошибке.
inline std::string calc_eval(const std::string& expr, std::string* value_out = nullptr) {
    if (expr.empty() || expr.size() > 256) return "";
    CalcParser p(expr);
    double v = p.parse();
    if (!p.ok || !std::isfinite(v)) return "";
    std::string vs = calc_format(v);
    if (value_out) *value_out = vs;
    return expr + " = " + vs;
}

// Находит первый тег <calc>...</calc>; возвращает true и содержимое.
inline bool calc_extract(const std::string& text, std::string& expr, size_t* a = nullptr, size_t* b = nullptr) {
    size_t p = text.find("<calc>");
    if (p == std::string::npos) return false;
    size_t q = text.find("</calc>", p + 6);
    if (q == std::string::npos) return false;
    expr = text.substr(p + 6, q - (p + 6));
    while (!expr.empty() && std::isspace((unsigned char)expr.front())) expr.erase(expr.begin());
    while (!expr.empty() && std::isspace((unsigned char)expr.back())) expr.pop_back();
    if (a) *a = p;
    if (b) *b = q + 7;
    return !expr.empty();
}

// Замена всех <calc>expr</calc> на результат (или "?" если не вычислимо).
inline std::string calc_apply(std::string text) {
    size_t pos = 0;
    while (true) {
        size_t p = text.find("<calc>", pos);
        if (p == std::string::npos) break;
        size_t q = text.find("</calc>", p + 6);
        if (q == std::string::npos) break;
        std::string expr = text.substr(p + 6, q - (p + 6));
        std::string val;
        std::string res = calc_eval(expr, &val);
        std::string rep = res.empty() ? "?" : val;
        text.replace(p, q + 7 - p, rep);
        pos = p + rep.size();
    }
    return text;
}

} // namespace ym
