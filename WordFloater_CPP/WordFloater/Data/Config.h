#pragma once
#include <string>
#include <vector>
#include <filesystem>

namespace wf {

// 运行时配置（对应 Python 的 config.json）
struct Config {
    int font_size = 16;
    int words_per_page = 5;
    int refresh_interval = 5;       // 秒
    double opacity = 0.85;
    std::vector<std::wstring> word_books;
    std::wstring active_book;
    std::wstring active_source = L"builtin";
};

// ---- 路径管理（与 Python 版一致：配置/数据放在 exe 同级目录）----

// exe 所在目录（持久化数据目录）
std::filesystem::path base_dir();
std::filesystem::path config_path();         // base_dir / "config.json"
std::filesystem::path builtin_csv_path();    // base_dir / "builtin.csv"

// 读取配置，文件缺失或损坏时返回默认值
Config load_config();

// 写出配置（UTF-8，缩进 2 空格）
void save_config(const Config& cfg);

} // namespace wf
