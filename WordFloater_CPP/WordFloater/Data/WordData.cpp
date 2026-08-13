#include "pch.h"
#include "WordData.h"
#include "CsvManager.h"

namespace wf {
namespace {

std::wstring norm(const std::wstring& p) {
    std::error_code ec;
    auto abs = std::filesystem::absolute(p, ec);
    if (ec) return p;
    return abs.lexically_normal().wstring();
}

std::wstring basename_no_ext(const std::wstring& p) {
    std::filesystem::path fp(p);
    return fp.stem().wstring();
}

} // namespace

WordData::WordData() : rng_(std::random_device{}()) {
    config = load_config();
    active_source_ = config.active_source.empty() ? L"builtin" : config.active_source;

    load_builtin_csv(builtin_wb_, vocab_);
    load_all_books();
    refresh_active();
}

void WordData::sync() { save_builtin_csv(builtin_wb_, vocab_); }

void WordData::refresh_active() {
    if (active_source_ == L"builtin") {
        active_words_ = builtin_wb_;
    } else if (active_source_ == L"vocab") {
        active_words_.clear();
        active_words_.reserve(vocab_.size());
        for (const auto& v : vocab_) active_words_.push_back({v.word, v.meaning});
    } else {
        auto it = books_.find(active_source_);
        if (it != books_.end()) active_words_ = it->second;
        else active_words_.clear();
    }
}

void WordData::switch_source(const std::wstring& source) {
    active_source_ = source;
    config.active_source = source;
    save_config(config);
    refresh_active();
}

std::wstring WordData::get_active_book_name() const {
    if (active_source_ == L"builtin") return L"内置单词本(" + std::to_wstring(builtin_wb_.size()) + L")";
    if (active_source_ == L"vocab") return L"生词本(" + std::to_wstring(vocab_.size()) + L")";
    auto it = books_.find(active_source_);
    if (it != books_.end()) return basename_no_ext(active_source_);
    return L"未选择";
}

std::vector<WordPair> WordData::get_random_words(int count) {
    std::vector<WordPair> out;
    if (active_words_.empty() || count <= 0) return out;
    if ((int)active_words_.size() <= count) {
        out = active_words_;
        std::shuffle(out.begin(), out.end(), rng_);
        return out;
    }
    std::sample(active_words_.begin(), active_words_.end(), std::back_inserter(out),
                (std::ptrdiff_t)count, rng_);
    std::shuffle(out.begin(), out.end(), rng_);
    return out;
}

void WordData::load_all_books() {
    std::vector<std::wstring> keep;
    for (const auto& path : config.word_books) {
        std::wstring abs_path = norm(path);
        auto words = parse_csv_words(abs_path);
        if (!words.empty()) {
            books_[abs_path] = std::move(words);
            keep.push_back(abs_path);
        }
    }
    if (keep.size() != config.word_books.size()) {
        config.word_books = keep;
        save_config(config);
    }
}

int WordData::add_book(const std::wstring& filepath) {
    std::wstring abs_path = norm(filepath);
    auto it = books_.find(abs_path);
    if (it != books_.end()) return (int)it->second.size();
    auto words = parse_csv_words(abs_path);
    if (words.empty()) return 0;
    books_[abs_path] = std::move(words);
    bool exists = false;
    for (const auto& p : config.word_books) if (p == abs_path) { exists = true; break; }
    if (!exists) { config.word_books.push_back(abs_path); save_config(config); }
    return (int)books_[abs_path].size();
}

std::pair<std::wstring, int> WordData::add_book_and_copy(const std::wstring& filepath) {
    std::wstring abs_path = norm(filepath);
    std::filesystem::path src(abs_path);
    std::wstring basename = src.filename().wstring();
    std::filesystem::path dest = base_dir() / basename;
    std::wstring dest_w = dest.wstring();

    if (std::filesystem::weakly_canonical(src) != std::filesystem::weakly_canonical(dest)) {
        std::error_code ec;
        std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) return {L"", 0};
    }

    std::wstring abs_dest = norm(dest_w);
    auto words = parse_csv_words(abs_dest);
    if (words.empty()) return {abs_dest, 0};
    books_[abs_dest] = std::move(words);

    bool exists = false;
    for (const auto& p : config.word_books) if (p == abs_dest) { exists = true; break; }
    if (!exists) config.word_books.push_back(abs_dest);
    // 替换旧的同名路径
    config.word_books.erase(std::remove(config.word_books.begin(), config.word_books.end(), abs_path),
                            config.word_books.end());
    save_config(config);
    return {abs_dest, (int)books_[abs_dest].size()};
}

void WordData::remove_book(const std::wstring& filepath) {
    std::wstring abs_path = norm(filepath);
    books_.erase(abs_path);
    config.word_books.erase(std::remove(config.word_books.begin(), config.word_books.end(), abs_path),
                            config.word_books.end());
    if (config.active_book == abs_path) config.active_book.clear();
    save_config(config);
}

// ---- 内置单词本 ----

void WordData::add_builtin_word(const std::wstring& word, const std::wstring& meaning) {
    builtin_wb_.push_back({word, meaning});
    sync();
    if (active_source_ == L"builtin") refresh_active();
}

void WordData::delete_builtin_word(const std::wstring& word) {
    builtin_wb_.erase(std::remove_if(builtin_wb_.begin(), builtin_wb_.end(),
                                     [&](const WordPair& w){ return w.word == word; }),
                       builtin_wb_.end());
    sync();
    if (active_source_ == L"builtin") refresh_active();
}

int WordData::batch_delete_builtin_words(const std::vector<std::wstring>& words) {
    std::unordered_set<std::wstring> ws(words.begin(), words.end());
    size_t before = builtin_wb_.size();
    builtin_wb_.erase(std::remove_if(builtin_wb_.begin(), builtin_wb_.end(),
                                     [&](const WordPair& w){ return ws.count(w.word) > 0; }),
                       builtin_wb_.end());
    sync();
    if (active_source_ == L"builtin") refresh_active();
    return (int)(before - builtin_wb_.size());
}

// ---- 生词本 ----

void WordData::add_vocab(const std::wstring& word, const std::wstring& meaning) {
    for (const auto& v : vocab_) if (v.word == word) return; // 已存在
    vocab_.push_back({word, meaning, 3});
    sync();
    if (active_source_ == L"vocab") refresh_active();
}

void WordData::vocab_correct(const std::wstring& word) {
    for (size_t i = 0; i < vocab_.size(); ++i) {
        if (vocab_[i].word == word) {
            int np = vocab_[i].proficiency - 1;
            if (np <= 0) vocab_.erase(vocab_.begin() + (std::ptrdiff_t)i);
            else vocab_[i].proficiency = np;
            sync();
            if (active_source_ == L"vocab") refresh_active();
            return;
        }
    }
}

void WordData::vocab_wrong(const std::wstring& word) {
    for (auto& v : vocab_) {
        if (v.word == word) {
            v.proficiency = std::min(v.proficiency + 1, 99);
            sync();
            return;
        }
    }
}

void WordData::delete_vocab_word(const std::wstring& word) {
    vocab_.erase(std::remove_if(vocab_.begin(), vocab_.end(),
                                [&](const VocabWord& v){ return v.word == word; }),
                 vocab_.end());
    sync();
    if (active_source_ == L"vocab") refresh_active();
}

int WordData::batch_delete_vocab_words(const std::vector<std::wstring>& words) {
    std::unordered_set<std::wstring> ws(words.begin(), words.end());
    size_t before = vocab_.size();
    vocab_.erase(std::remove_if(vocab_.begin(), vocab_.end(),
                                [&](const VocabWord& v){ return ws.count(v.word) > 0; }),
                 vocab_.end());
    sync();
    if (active_source_ == L"vocab") refresh_active();
    return (int)(before - vocab_.size());
}

} // namespace wf
