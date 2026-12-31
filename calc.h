// Калькулятор Yingmao: безопасный вычислитель арифметических выражений + обработка тега <calc>...</calc>.
// Без eval, без доступа к системе: только числа, + - * / % ^ ( ), функции.
#pragma once
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <regex>
#include <utility>
#include <ctime>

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

// ---- Единицы измерения и авто-подсказка калькулятора ----
inline std::string calc_lower(std::string x) {
    for (size_t i = 0; i < x.size();) {
        unsigned char c = (unsigned char)x[i];
        if (c >= 'A' && c <= 'Z') { x[i] = (char)(c - 'A' + 'a'); i++; }
        else if (c == 0xD0 && i + 1 < x.size() && (unsigned char)x[i+1] >= 0x90 && (unsigned char)x[i+1] <= 0xAF) {
            x[i+1] = (char)((unsigned char)x[i+1] + 0x20); i += 2;
        } else if (c == 0xD0 && i + 1 < x.size() && (unsigned char)x[i+1] == 0x81) {
            x[i] = (char)0xD1; x[i+1] = (char)0x91; i += 2;
        } else i++;
    }
    return x;
}

struct CalcUnit { const char* dim; double f; };
inline const CalcUnit* calc_find_unit(const std::string& u) {
    static const std::vector<std::pair<std::string, CalcUnit>> tab = {
        {"мм",{"len",0.001}},{"миллиметр",{"len",0.001}},{"миллиметра",{"len",0.001}},{"миллиметры",{"len",0.001}},{"миллиметров",{"len",0.001}},{"mm",{"len",0.001}},
        {"см",{"len",0.01}},{"сантиметр",{"len",0.01}},{"сантиметра",{"len",0.01}},{"сантиметры",{"len",0.01}},{"сантиметров",{"len",0.01}},{"cm",{"len",0.01}},
        {"дм",{"len",0.1}},{"дециметр",{"len",0.1}},{"дм",{"len",0.1}},
        {"м",{"len",1.0}},{"метр",{"len",1.0}},{"метра",{"len",1.0}},{"метры",{"len",1.0}},{"метров",{"len",1.0}},{"m",{"len",1.0}},
        {"км",{"len",1000.0}},{"километр",{"len",1000.0}},{"километра",{"len",1000.0}},{"километры",{"len",1000.0}},{"километров",{"len",1000.0}},{"km",{"len",1000.0}},
        {"миля",{"len",1609.344}},{"мили",{"len",1609.344}},{"миль",{"len",1609.344}},{"mile",{"len",1609.344}},{"miles",{"len",1609.344}},{"mi",{"len",1609.344}},
        {"ярд",{"len",0.9144}},{"ярда",{"len",0.9144}},{"ярдов",{"len",0.9144}},{"yard",{"len",0.9144}},{"yd",{"len",0.9144}},
        {"фут",{"len",0.3048}},{"фута",{"len",0.3048}},{"футов",{"len",0.3048}},{"foot",{"len",0.3048}},{"feet",{"len",0.3048}},{"ft",{"len",0.3048}},
        {"дюйм",{"len",0.0254}},{"дюйма",{"len",0.0254}},{"дюймов",{"len",0.0254}},{"inch",{"len",0.0254}},{"in",{"len",0.0254}},
        {"мг",{"mass",1e-6}},{"миллиграмм",{"mass",1e-6}},{"mg",{"mass",1e-6}},
        {"г",{"mass",0.001}},{"грамм",{"mass",0.001}},{"грамма",{"mass",0.001}},{"граммы",{"mass",0.001}},{"граммов",{"mass",0.001}},{"g",{"mass",0.001}},
        {"кг",{"mass",1.0}},{"килограмм",{"mass",1.0}},{"килограмма",{"mass",1.0}},{"килограммы",{"mass",1.0}},{"килограммов",{"mass",1.0}},{"kg",{"mass",1.0}},
        {"центнер",{"mass",100.0}},{"центнера",{"mass",100.0}},{"центнеров",{"mass",100.0}},
        {"т",{"mass",1000.0}},{"тонна",{"mass",1000.0}},{"тонны",{"mass",1000.0}},{"тонн",{"mass",1000.0}},{"ton",{"mass",1000.0}},{"tonne",{"mass",1000.0}},
        {"фунт",{"mass",0.45359237}},{"фунта",{"mass",0.45359237}},{"фунтов",{"mass",0.45359237}},{"pound",{"mass",0.45359237}},{"lb",{"mass",0.45359237}},{"lbs",{"mass",0.45359237}},
        {"унция",{"mass",0.028349523125}},{"унции",{"mass",0.028349523125}},{"унций",{"mass",0.028349523125}},{"ounce",{"mass",0.028349523125}},{"oz",{"mass",0.028349523125}},
        {"сек",{"time",1.0}},{"секунда",{"time",1.0}},{"секунды",{"time",1.0}},{"секунд",{"time",1.0}},{"с",{"time",1.0}},{"sec",{"time",1.0}},{"s",{"time",1.0}},
        {"мин",{"time",60.0}},{"минута",{"time",60.0}},{"минуты",{"time",60.0}},{"минут",{"time",60.0}},{"min",{"time",60.0}},
        {"час",{"time",3600.0}},{"часа",{"time",3600.0}},{"часов",{"time",3600.0}},{"ч",{"time",3600.0}},{"hour",{"time",3600.0}},{"hours",{"time",3600.0}},{"h",{"time",3600.0}},
        {"сутки",{"time",86400.0}},{"суток",{"time",86400.0}},{"день",{"time",86400.0}},{"дня",{"time",86400.0}},{"дней",{"time",86400.0}},{"day",{"time",86400.0}},{"days",{"time",86400.0}},
        {"неделя",{"time",604800.0}},{"недели",{"time",604800.0}},{"недель",{"time",604800.0}},{"week",{"time",604800.0}},{"weeks",{"time",604800.0}},
        {"мл",{"vol",0.001}},{"миллилитр",{"vol",0.001}},{"миллилитра",{"vol",0.001}},{"миллилитры",{"vol",0.001}},{"миллилитров",{"vol",0.001}},{"ml",{"vol",0.001}},
        {"л",{"vol",1.0}},{"литр",{"vol",1.0}},{"литра",{"vol",1.0}},{"литры",{"vol",1.0}},{"литров",{"vol",1.0}},{"l",{"vol",1.0}},
        {"галлон",{"vol",3.785411784}},{"галлона",{"vol",3.785411784}},{"галлонов",{"vol",3.785411784}},{"gallon",{"vol",3.785411784}},
        {"c",{"temp",0}},{"°c",{"temp",0}},{"ц",{"temp",0}},{"цельсий",{"temp",0}},{"цельсия",{"temp",0}},{"celsius",{"temp",0}},
        {"f",{"temp",1}},{"°f",{"temp",1}},{"ф",{"temp",1}},{"фарингейт",{"temp",1}},{"фарингейта",{"temp",1}},{"fahrenheit",{"temp",1}},
        {"k",{"temp",2}},{"°k",{"temp",2}},{"к",{"temp",2}},{"кельвин",{"temp",2}},{"кельвина",{"temp",2}},{"kelvin",{"temp",2}},
        {"байт",{"data",1.0}},{"байта",{"data",1.0}},{"байтов",{"data",1.0}},{"byte",{"data",1.0}},{"bytes",{"data",1.0}},{"b",{"data",1.0}},
        {"кб",{"data",1024.0}},{"килобайт",{"data",1024.0}},{"килобайта",{"data",1024.0}},{"kb",{"data",1024.0}},{"kib",{"data",1024.0}},
        {"мб",{"data",1048576.0}},{"мегабайт",{"data",1048576.0}},{"мегабайта",{"data",1048576.0}},{"mb",{"data",1048576.0}},{"mib",{"data",1048576.0}},
        {"гб",{"data",1073741824.0}},{"гигабайт",{"data",1073741824.0}},{"гигабайта",{"data",1073741824.0}},{"gb",{"data",1073741824.0}},{"gib",{"data",1073741824.0}},
    };
    std::string l = calc_lower(u);
    while (!l.empty() && (l.back() == '.' || l.back() == ',' || l.back() == '?' || l.back() == '!')) l.pop_back();
    for (const auto& kv : tab) if (kv.first == l) return &kv.second;
    return nullptr;
}

inline double calc_temp_to_k(double v, int t) { return t == 0 ? v + 273.15 : (t == 1 ? (v - 32.0) * 5.0 / 9.0 + 273.15 : v); }
inline double calc_temp_from_k(double k, int t) { return t == 0 ? k - 273.15 : (t == 1 ? (k - 273.15) * 9.0 / 5.0 + 32.0 : k); }


inline std::string calc_unit_display(const std::string& raw) {
    std::string u = calc_lower(raw);
    while (!u.empty() && (u.back()=='.'||u.back()==','||u.back()=='?'||u.back()=='!')) u.pop_back();
    auto has = [&](const char* x){ return u.find(x) != std::string::npos; };
    if (has("мм")||has("миллиметр")||u=="mm") return "мм";
    if (has("см")||has("сантиметр")||u=="cm") return "см";
    if (has("дм")||has("дециметр")||u=="dm") return "дм";
    if (has("км")||has("километр")||u=="km") return "км";
    if (has("м")||has("метр")||u=="m") return "м";
    if (has("мил")||has("mile")||u=="mi") return "миль";
    if (has("ярд")||u=="yd"||has("yard")) return "ярд";
    if (has("фут")||u=="ft"||has("foot")||has("feet")) return "фут";
    if (has("дюйм")||u=="in"||has("inch")) return "дюйм";
    if (has("мг")||has("миллиграмм")||u=="mg") return "мг";
    if (has("кг")||has("килограмм")||u=="kg") return "кг";
    if (has("г")||has("грамм")||u=="g") return "г";
    if (has("центнер")) return "ц";
    if (has("тонн")||u=="т"||u=="ton"||u=="tonne") return "т";
    if (has("фунт")||u=="lb"||u=="lbs"||has("pound")) return "фунт";
    if (has("унци")||u=="oz"||has("ounce")) return "унция";
    if (has("сек")||u=="с"||u=="s"||u=="sec") return "сек";
    if (has("мин")||u=="min") return "мин";
    if (has("час")||u=="ч"||u=="h"||has("hour")) return "ч";
    if (has("сут")||has("день")||has("дня")||has("дней")||u=="day"||u=="days") return "сут";
    if (has("недел")||u=="week"||u=="weeks") return "нед";
    if (has("галлон")||has("gallon")) return "галлон";
    if (has("л")||u=="l") return "л";
    if (has("мл")||u=="ml") return "мл";
    if (u.find("c")!=std::string::npos||has("цельс")) return "°C";
    if (u.find("f")!=std::string::npos||has("фаринг")) return "°F";
    if (u.find("k")!=std::string::npos||has("кельвин")) return "K";
    if (has("байт")||has("byte")||u=="b") return "Б";
    if (has("кб")||has("килобайт")||u=="kb"||u=="kib") return "КБ";
    if (has("мб")||has("мегабайт")||u=="mb"||u=="mib") return "МБ";
    if (has("гб")||has("гигабайт")||u=="gb"||u=="gib") return "ГБ";
    return raw;
}


inline std::string calc_today_str() {
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    static const char* months[] = {"января","февраля","марта","апреля","мая","июня","июля","августа","сентября","октября","ноября","декабря"};
    char buf[80];
    std::snprintf(buf, sizeof(buf), "%d %s %d, %02d:%02d", tmv.tm_mday, months[(tmv.tm_mon + 12) % 12], tmv.tm_year + 1900, tmv.tm_hour, tmv.tm_min);
    return buf;
}


inline std::string calc_date_answer(const std::string& text) {
    std::string t = calc_lower(text);
    auto has = [&](const char* x){ return t.find(x) != std::string::npos; };
    bool aboutRelease = has("выход") || has("релиз") || has("рождения") || has("выпуск") || has("вышла") || has("вышел");
    bool askDate = !aboutRelease && (has("сегодня дата") || has("сегодняшняя дата") || has("какая дата") || has("какое сегодня число") ||
                   has("сегодня число") || has("какое число") || has("сегодня день") || has("день недели") || has("какой сегодня день"));
    bool askYear = has("сейчас год") || has("сегодня год") || has("какой год") || has("какой сейчас год") || has("текущий год");
    bool askTime = has("который час") || has("сколько времени") || has("текущее время");
    if (!askDate && !askYear && !askTime) return "";
    time_t tt = time(nullptr);
    struct tm tmv; localtime_r(&tt, &tmv);
    static const char* months[] = {"января","февраля","марта","апреля","мая","июня","июля","августа","сентября","октября","ноября","декабря"};
    static const char* days[] = {"воскресенье","понедельник","вторник","среда","четверг","пятница","суббота"};
    int y = tmv.tm_year + 1900;
    char buf[160];
    if (askTime && !askDate && !askYear)
        std::snprintf(buf, sizeof(buf), "Сейчас %02d:%02d.", tmv.tm_hour, tmv.tm_min);
    else if (askYear && !askDate)
        std::snprintf(buf, sizeof(buf), "Сейчас %d год.", y);
    else
        std::snprintf(buf, sizeof(buf), "Сегодня %d %s %d года, %s.", tmv.tm_mday, months[(tmv.tm_mon + 12) % 12], y, days[(tmv.tm_wday + 7) % 7]);
    return buf;
}

// Авто-подсказка для промпта: "17*23 = 391" или "15 км = 15000 м".
inline std::string calc_hint_for(const std::string& text) {
    // единицы
    {
        std::regex re(R"regex((-?\d+(?:[.,]\d+)?)\s*([^\s\d,.;?!<]+)\s*(?:в|во|to)\s*([^\s\d,.;?!<]+))regex", std::regex::icase);
        std::smatch m;
        if (std::regex_search(text, m, re)) {
            double num = 0.0;
            std::string s1 = m[1].str(); std::replace(s1.begin(), s1.end(), ',', '.');
            num = std::strtod(s1.c_str(), nullptr);
            const CalcUnit* a = calc_find_unit(m[2].str());
            const CalcUnit* b = calc_find_unit(m[3].str());
            if (a && b && std::string(a->dim) == b->dim) {
                double res;
                if (std::string(a->dim) == "temp") {
                    int ta = (int)a->f, tb = (int)b->f;
                    res = calc_temp_from_k(calc_temp_to_k(num, ta), tb);
                } else res = num * a->f / b->f;
                std::string u1 = calc_lower(m[2].str()), u2 = calc_lower(m[3].str());
                while (!u2.empty() && (u2.back() == '.' || u2.back() == ',' || u2.back() == '?' || u2.back() == '!')) u2.pop_back();
                while (!u2.empty() && std::isspace((unsigned char)u2.back())) u2.pop_back();
                return m[1].str() + " " + calc_unit_display(m[2].str()) + " = " + calc_format(res) + " " + calc_unit_display(m[3].str());
            }
        }
    }
    // арифметика
    {
        std::regex re(R"regex([0-9(][0-9\s.,()+\-*/^%]*[+\-*/^%][0-9\s.,()+\-*/^%]*[0-9)])regex");
        auto begin = std::sregex_iterator(text.begin(), text.end(), re), end = std::sregex_iterator();
        for (auto it = begin; it != end; ++it) {
            std::string e = it->str();
            while (!e.empty() && std::isspace((unsigned char)e.front())) e.erase(e.begin());
            while (!e.empty() && (std::isspace((unsigned char)e.back()) || e.back()=='.' || e.back()==',' || e.back()=='?' || e.back()=='!')) e.pop_back();
            if (e.size() < 3) continue;
            std::string v;
            std::string r = calc_eval(e, &v);
            if (!r.empty()) return e + " = " + v;
        }
    }
    return "";
}

} // namespace ym
