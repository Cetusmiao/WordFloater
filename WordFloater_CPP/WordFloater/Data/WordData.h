#pragma once
#include <string>
#include <vector>
#include <map>
#include <optional>
#include "../Models/Word.h"
#include "Config.h"

namespace wf {

// 单词数据管理器（移植自 Python WordData）
// 管理：内置单词本、生词本、外部 CSV 辞书的加载/切换/增删与熟练度系统。
class WordData {
public:
    WordData();

    Config config;   // 运行时配置（对外可读写，写后需 save_config）

    // ---- 激活源切换：'builtin' / 'vocab' / 外部文件绝对路径 ----
    void switch_source(const std::wstring& source);

    std::wstring get_active_book_name() const;

    // 从当前激活源随机抽取 count 个（不重复）
    std::vector<WordPair> get_random_words(int count);

    // ---- 外部单词本 ----
    int add_book(const std::wstring& filepath);                                  // 已加载则返回数量
    std::pair<std::wstring, int> add_book_and_copy(const std::wstring& filepath); // 复制到 exe 目录后加载
    void remove_book(const std::wstring& filepath);

    // ---- 内置单词本 ----
    void add_builtin_word(const std::wstring& word, const std::wstring& meaning);
    void delete_builtin_word(const std::wstring& word);
    int batch_delete_builtin_words(const std::vector<std::wstring>& words);

    // ---- 生词本（熟练度系统：新词=3，答对-1，答错+1，降为0删除） ----
    void add_vocab(const std::wstring& word, const std::wstring& meaning);
    void vocab_correct(const std::wstring& word);
    void vocab_wrong(const std::wstring& word);
    void delete_vocab_word(const std::wstring& word);
    int batch_delete_vocab_words(const std::vector<std::wstring>& words);

    // 公共状态（只读访问用）
    const std::vector<WordPair>& builtin_wb() const { return builtin_wb_; }
    const std::vector<VocabWord>& vocab() const { return vocab_; }
    const std::map<std::wstring, std::vector<WordPair>>& books() const { return books_; }
    const std::wstring& active_source() const { return active_source_; }
    const std::vector<WordPair>& active_words() const { return active_words_; }

    // 修改内置/生词本后需要保存
    void sync();

private:
    void refresh_active();
    void load_all_books();

    std::vector<WordPair> builtin_wb_;
    std::vector<VocabWord> vocab_;
    std::map<std::wstring, std::vector<WordPair>> books_; // abs_path -> words
    std::vector<WordPair> active_words_;
    std::wstring active_source_;
    std::mt19937 rng_;
};

} // namespace wf
