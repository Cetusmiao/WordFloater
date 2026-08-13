#include "pch.h"
#include "Config.h"
#include <windows.h>

namespace wf {
namespace {

// UTF-8(可能带 BOM) -> UTF-16
std::wstring utf8_to_wide(std::string_view s) {
    const char* p = s.data();
    size_t n = s.size();
    // 跳过 UTF-8 BOM
    if (n >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) {
        p += 3;
        n -= 3;
    }
    if (n == 0) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, p, (int)n, nullptr, 0);
    std::wstring out(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, p, (int)n, out.data(), len);
    return out;
}

// UTF-16 -> UTF-8
std::string wide_to_utf8(std::wstring_view s) {
    if (s.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), len, nullptr, nullptr);
    return out;
}

bool read_all_bytes(const std::filesystem::path& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

} // namespace

std::filesystem::path base_dir() {
    wchar_t buf[MAX_PATH] = {0};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::filesystem::path p(buf);
    return p.parent_path();
}

std::filesystem::path config_path() { return base_dir() / L"config.json"; }
std::filesystem::path builtin_csv_path() { return base_dir() / L"builtin.csv"; }

Config load_config() {
    Config cfg;
    std::string bytes;
    if (!read_all_bytes(config_path(), bytes)) return cfg;
    std::wstring text = utf8_to_wide(bytes);
    try {
        using namespace winrt::Windows::Data::Json;
        JsonObject obj = JsonObject::Parse(text);
        if (obj.HasKey(L"font_size")) cfg.font_size = (int)obj.GetNamedNumber(L"font_size");
        if (obj.HasKey(L"words_per_page")) cfg.words_per_page = (int)obj.GetNamedNumber(L"words_per_page");
        if (obj.HasKey(L"refresh_interval")) cfg.refresh_interval = (int)obj.GetNamedNumber(L"refresh_interval");
        if (obj.HasKey(L"opacity")) cfg.opacity = obj.GetNamedNumber(L"opacity");
        if (obj.HasKey(L"active_book")) cfg.active_book = obj.GetNamedString(L"active_book").c_str();
        if (obj.HasKey(L"active_source")) cfg.active_source = obj.GetNamedString(L"active_source").c_str();
        if (obj.HasKey(L"word_books")) {
            auto arr = obj.GetNamedArray(L"word_books");
            cfg.word_books.clear();
            cfg.word_books.reserve(arr.Size());
            for (uint32_t i = 0; i < arr.Size(); ++i) {
                cfg.word_books.push_back(arr.GetStringAt(i).c_str());
            }
        }
    } catch (...) {
        // 损坏则用默认
    }
    return cfg;
}

void save_config(const Config& cfg) {
    try {
        using namespace winrt::Windows::Data::Json;
        JsonObject obj;
        obj.SetNamedValue(L"font_size", JsonValue::CreateNumberValue(cfg.font_size));
        obj.SetNamedValue(L"words_per_page", JsonValue::CreateNumberValue(cfg.words_per_page));
        obj.SetNamedValue(L"refresh_interval", JsonValue::CreateNumberValue(cfg.refresh_interval));
        obj.SetNamedValue(L"opacity", JsonValue::CreateNumberValue(cfg.opacity));
        obj.SetNamedValue(L"active_book", JsonValue::CreateStringValue(cfg.active_book));
        obj.SetNamedValue(L"active_source", JsonValue::CreateStringValue(cfg.active_source));
        JsonArray arr;
        for (const auto& p : cfg.word_books) arr.Append(JsonValue::CreateStringValue(p));
        obj.SetNamedValue(L"word_books", arr);

        winrt::hstring s = obj.Stringify();
        std::string utf8 = wide_to_utf8(s);
        std::ofstream f(config_path(), std::ios::binary | std::ios::trunc);
        if (f) f.write(utf8.data(), (std::streamsize)utf8.size());
    } catch (...) {
        // 忽略写失败
    }
}

} // namespace wf
