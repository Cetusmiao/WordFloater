#include "pch.h"
#include "CsvManager.h"
#include "Config.h"
#include <windows.h>

namespace wf {
namespace {

bool read_all_bytes(const std::filesystem::path& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

// 尝试用指定代码页把字节解码为 UTF-16，strict 控制是否允许无效字节
bool try_decode(std::string_view bytes, UINT cp, bool strict, std::wstring& out) {
    if (bytes.empty()) { out.clear(); return true; }
    DWORD flags = strict ? MB_ERR_INVALID_CHARS : 0;
    int len = MultiByteToWideChar(cp, flags, bytes.data(), (int)bytes.size(), nullptr, 0);
    if (len <= 0) return false;
    out.resize(len);
    int got = MultiByteToWideChar(cp, flags, bytes.data(), (int)bytes.size(), out.data(), len);
    if (got <= 0) return false;
    out.resize(got);
    return true;
}

// 去掉行尾 \r
void rstrip_cr(std::wstring& s) {
    while (!s.empty() && (s.back() == L'\r' || s.back() == L'\n')) s.pop_back();
}

// 简易 CSV 行解析：支持引号包裹字段与 "" 转义
std::vector<std::wstring> split_csv_line(const std::wstring& line) {
    std::vector<std::wstring> out;
    std::wstring field;
    bool in_quotes = false;
    for (size_t i = 0; i < line.size(); ++i) {
        wchar_t c = line[i];
        if (in_quotes) {
            if (c == L'"') {
                if (i + 1 < line.size() && line[i + 1] == L'"') { field.push_back(L'"'); ++i; }
                else in_quotes = false;
            } else {
                field.push_back(c);
            }
        } else {
            if (c == L'"') in_quotes = true;
            else if (c == L',') { out.push_back(field); field.clear(); }
            else field.push_back(c);
        }
    }
    out.push_back(field);
    return out;
}

std::wstring trim(const std::wstring& s) {
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return {};
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

const std::unordered_set<std::wstring>& header_keywords() {
    static const std::unordered_set<std::wstring> kw = {
        L"word", L"meaning", L"单词", L"释义", L"english", L"chinese", L"中文", L"英文"
    };
    return kw;
}

bool is_header(const std::wstring& w, const std::wstring& m) {
    auto lower = [](std::wstring s) {
        for (auto& c : s) c = (wchar_t)towlower(c);
        return s;
    };
    const auto& kw = header_keywords();
    return kw.count(lower(w)) || kw.count(lower(m));
}

} // namespace

std::wstring read_text_auto_encoding(const std::filesystem::path& path) {
    std::string bytes;
    if (!read_all_bytes(path, bytes)) return {};

    const char* p = bytes.data();
    size_t n = bytes.size();
    // 跳过 UTF-8 BOM
    std::string_view view(p, n);
    if (n >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
        view = {p + 3, n - 3};
    }
    std::wstring out;
    // UTF-8（严格）
    if (try_decode(view, CP_UTF8, true, out)) return out;
    // GBK (936)
    if (try_decode(view, 936, false, out)) return out;
    // GB18030 (54936)
    if (try_decode(view, 54936, false, out)) return out;
    return {};
}

void load_builtin_csv(std::vector<WordPair>& wb, std::vector<VocabWord>& vocab) {
    wb.clear();
    vocab.clear();
    auto path = builtin_csv_path();
    std::wstring text = read_text_auto_encoding(path);
    if (text.empty()) return;

    std::wistringstream ss(text);
    std::wstring line;
    while (std::getline(ss, line)) {
        rstrip_cr(line);
        if (line.empty()) continue;
        auto cols = split_csv_line(line);
        auto get = [&](size_t i) -> std::wstring { return i < cols.size() ? trim(cols[i]) : L""; };
        std::wstring w1 = get(0), m1 = get(1);
        std::wstring w2 = get(2), m2 = get(3), p2 = get(4);
        if (!w1.empty() && !m1.empty()) wb.push_back({w1, m1});
        if (!w2.empty() && !m2.empty() && !p2.empty()) {
            try { vocab.push_back({w2, m2, std::stoi(p2)}); }
            catch (...) {}
        }
    }
}

void save_builtin_csv(const std::vector<WordPair>& wb, const std::vector<VocabWord>& vocab) {
    size_t max_len = std::max(wb.size(), vocab.size());
    std::ostringstream out;
    // 写 UTF-8 BOM
    out << (char)0xEF << (char)0xBB << (char)0xBF;
    for (size_t i = 0; i < max_len; ++i) {
        std::wstring w1, m1, w2, m2, p2;
        if (i < wb.size()) { w1 = wb[i].word; m1 = wb[i].meaning; }
        if (i < vocab.size()) { w2 = vocab[i].word; m2 = vocab[i].meaning; p2 = std::to_wstring(vocab[i].proficiency); }
        auto enc = [](const std::wstring& s) {
            int len = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
            std::string b(len, '\0');
            WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), b.data(), len, nullptr, nullptr);
            return b;
        };
        out << enc(w1) << ',' << enc(m1) << ',' << enc(w2) << ',' << enc(m2) << ',' << enc(p2) << '\n';
    }
    std::ofstream f(builtin_csv_path(), std::ios::binary | std::ios::trunc);
    if (f) f.write(out.str().data(), (std::streamsize)out.str().size());
}

std::vector<WordPair> parse_csv_words(const std::wstring& path) {
    std::vector<WordPair> words;
    std::filesystem::path fp(path);
    std::wstring text = read_text_auto_encoding(fp);
    if (text.empty()) return words;

    std::wistringstream ss(text);
    std::wstring line;
    while (std::getline(ss, line)) {
        rstrip_cr(line);
        if (line.empty()) continue;
        auto cols = split_csv_line(line);
        for (size_t i = 0; i + 1 < cols.size(); i += 2) {
            std::wstring w = trim(cols[i]);
            std::wstring m = trim(cols[i + 1]);
            if (!w.empty() && !m.empty() && !is_header(w, m)) words.push_back({w, m});
        }
    }
    return words;
}

} // namespace wf
