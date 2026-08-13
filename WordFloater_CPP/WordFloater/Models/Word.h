#pragma once
#include <string>

namespace wf {

// 内置单词本 / 外部辞书条目：单词 + 释义
struct WordPair {
    std::wstring word;
    std::wstring meaning;
};

// 生词本条目：单词 + 释义 + 熟练度
struct VocabWord {
    std::wstring word;
    std::wstring meaning;
    int proficiency = 3;
};

} // namespace wf
