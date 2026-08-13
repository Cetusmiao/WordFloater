#pragma once
#include <string>
#include <vector>
#include <filesystem>
#include "../Models/Word.h"

namespace wf {

// ---- 内置 builtin.csv (5 列: wb_word,wb_meaning,vocab_word,vocab_meaning,vocab_proficiency) ----
// 加载并紧凑化（跳过空字段行），保存时按最大行数补齐对齐。
void load_builtin_csv(std::vector<WordPair>& wb, std::vector<VocabWord>& vocab);
void save_builtin_csv(const std::vector<WordPair>& wb, const std::vector<VocabWord>& vocab);

// ---- 通用外部 CSV 解析 ----
// 两列一组（单词,释义），一行可有多组；自动过滤表头与空字段。
std::vector<WordPair> parse_csv_words(const std::wstring& path);

// 读取文件文本，自动检测编码：UTF-8(BOM) / UTF-8 / GBK(936) / GB18030(54936)
// 失败返回空串。
std::wstring read_text_auto_encoding(const std::filesystem::path& path);

} // namespace wf
