#include "pch.h"
#include "MainWindow.xaml.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Interop.h>
#include <commdlg.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Controls::Primitives;
using namespace Microsoft::UI::Xaml::Media;
using namespace Windows::UI;
using namespace Windows::Foundation;
namespace mp = winrt::Microsoft::UI;

namespace {

inline hstring H(const std::wstring& s) { return hstring(s); }

inline SolidColorBrush brush(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    return SolidColorBrush(ColorHelper::FromArgb(a, r, g, b));
}
inline SolidColorBrush brush(uint8_t r, uint8_t g, uint8_t b) { return brush(255, r, g, b); }

std::wstring pick_csv_file() {
    wchar_t buf[1024] = {0};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hInstance = nullptr;
    ofn.hwndOwner = nullptr;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = 1024;
    ofn.lpstrFilter = L"CSV (*.csv)\0*.csv\0All (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) return buf;
    return {};
}

void show_message(XamlRoot root, const std::wstring& title, const std::wstring& content) {
    try {
        ContentDialog d;
        d.XamlRoot(root);
        d.Title(box_value(H(title)));
        d.Content(box_value(H(content)));
        d.CloseButtonText(H(L"确定"));
        d.DefaultButton(ContentDialogButton::Close);
        d.ShowAsync();
    } catch (...) {}
}

} // namespace

namespace winrt::WordFloater::implementation
{
MainWindow::MainWindow() {
    InitializeComponent();
    m_data = std::make_shared<wf::WordData>();

    // 字母格子控件挂载
    m_letter = std::make_unique<wf::ui::LetterBox>();
    m_letter->Submitted = [this]{ OnSpellSubmit(); };
    SpellLetterHost().Children().Append(m_letter->Root());

    SetupChrome();
    RefreshBookLabel();
    RefreshVocabCount();
    UpdateNavActive();
    UpdateSourceHint();
    StartCurrentMode();
}

void MainWindow::SetupChrome() {
    try {
        ExtendsContentIntoTitleBar(true);
        SetTitleBar(AppTitleBar());
        auto aw = this->AppWindow();
        aw.Resize({1120, 760});
    } catch (...) {}
}

// ==================== 模式切换 ====================

void MainWindow::SwitchMode(const std::wstring& mode) {
    if (m_mode == mode) return;
    m_mode = mode;
    UpdateNavActive();
    UpdateSourceHint();
    StartCurrentMode();
}

void MainWindow::StartCurrentMode() {
    if (m_mode == L"spelling") {
        SpellingPanel().Visibility(Visibility::Visible);
        QuizPanel().Visibility(Visibility::Collapsed);
        StartSpelling();
    } else {
        SpellingPanel().Visibility(Visibility::Collapsed);
        QuizPanel().Visibility(Visibility::Visible);
        StartQuiz();
    }
}

// ==================== 拼写 ====================

void MainWindow::StartSpelling() {
    auto words = m_data->get_random_words(1);
    if (words.empty()) {
        m_spellingWord.reset();
        SpellMeaningText().Text(H(L"📭 单词本为空"));
        SpellMeaningText().Foreground(brush(255, 156, 163, 175));
        m_letter->ResetEmpty();
        m_letter->SetEnabled(false);
        SpellForgotBtn().IsEnabled(false);
        SpellForgotBtn().Visibility(Visibility::Visible);
        SpellNextBtn().Visibility(Visibility::Collapsed);
        return;
    }
    m_spellingWord = words[0];
    m_spellingAttempts = 0;
    m_spellingFinished = false;
    const auto& word = words[0].word;
    SpellMeaningText().Text(H(words[0].meaning));
    SpellMeaningText().Foreground(brush(255, 99, 102, 241));
    m_letter->SetWord(word);
    SpellForgotBtn().IsEnabled(true);
    SpellForgotBtn().Visibility(Visibility::Visible);
    SpellNextBtn().Visibility(Visibility::Collapsed);
    SpellNextBtn().IsEnabled(true);
    SpellFeedback().Text(H(L""));
    SpellFeedback().Foreground(brush(255, 107, 114, 128));
}

void MainWindow::OnSpellSubmit() {
    if (m_spellingFinished || !m_spellingWord) return;
    auto word = m_spellingWord->word;
    auto text = m_letter->GetText();
    if (text.empty()) return;
    // 统一小写比较
    auto lower = [](std::wstring s){ for (auto& c : s) c = (wchar_t)std::towlower(c); return s; };
    if (lower(text) == lower(word)) OnSpellCorrect();
    else OnSpellWrong();
}

void MainWindow::OnSpellCorrect() {
    m_spellingFinished = true;
    m_statCorrect++;
    UpdateStats();
    m_letter->RevealAll();
    SpellFeedback().Text(H(L"✅ 回答正确！  " + m_spellingWord->word));
    SpellFeedback().Foreground(brush(255, 16, 185, 129));
    if (m_data->active_source() == L"vocab") {
        m_data->vocab_correct(m_spellingWord->word);
        RefreshVocabCount();
    }
    FinishSpellWord();
}

void MainWindow::OnSpellWrong() {
    m_spellingAttempts++;
    auto word = m_spellingWord->word;
    if (m_spellingAttempts == 1) {
        // 首次错误：揭示一个未锁定位置字母
        std::vector<int> unrev;
        for (int i = 0; i < (int)word.size(); ++i) if (!m_letter->IsLocked(i)) unrev.push_back(i);
        if (!unrev.empty()) {
            std::mt19937 rng(std::random_device{}());
            int pos = unrev[rng() % unrev.size()];
            m_letter->RevealLetter(pos);
        }
        m_letter->ClearUnlocked();
        SpellFeedback().Text(H(L"❌ 再试一次，已给出一个字母提示"));
        SpellFeedback().Foreground(brush(255, 245, 158, 11));
    } else {
        // 再次错误：揭示完整单词并计入生词本
        m_spellingFinished = true;
        m_statWrong++;
        UpdateStats();
        m_letter->RevealAll();
        if (m_data->active_source() != L"vocab") m_data->add_vocab(word, m_spellingWord->meaning);
        else m_data->vocab_wrong(word);
        RefreshVocabCount();
        SpellFeedback().Text(H(L"❌ 正确答案：" + word));
        SpellFeedback().Foreground(brush(255, 239, 68, 68));
        FinishSpellWord();
    }
}

void MainWindow::FinishSpellWord() {
    m_letter->SetEnabled(false);
    SpellForgotBtn().IsEnabled(false);
    SpellForgotBtn().Visibility(Visibility::Collapsed);
    SpellNextBtn().Visibility(Visibility::Visible);
    try { SpellNextBtn().Focus(FocusState::Programmatic); } catch (...) {}
}

// ==================== 选择题 ====================

void MainWindow::StartQuiz() {
    int n = m_data->config.words_per_page;
    auto words = m_data->get_random_words(n);
    if ((int)words.size() < 2) {
        QuizQuestionText().Text(H(L"📭 单词不足，需要至少 2 个"));
        QuizQuestionText().Foreground(brush(255, 156, 163, 175));
        for (int i = 0; i < 4; ++i) GetQuizOpt(i).Visibility(Visibility::Collapsed);
        QuizNextBtn().Visibility(Visibility::Collapsed);
        return;
    }
    std::mt19937 rng(std::random_device{}());
    bool cn_to_en = (rng() & 1) == 0;
    auto target = words[0];
    std::vector<wf::WordPair> distractors;
    for (auto& w : words) if (w.word != target.word) distractors.push_back(w);
    std::shuffle(distractors.begin(), distractors.end(), rng);
    int option_count = std::min(4, (int)words.size());
    std::vector<wf::WordPair> pool;
    pool.push_back(target);
    for (int i = 0; i < option_count - 1 && i < (int)distractors.size(); ++i) pool.push_back(distractors[i]);
    std::shuffle(pool.begin(), pool.end(), rng);

    std::wstring question, answer;
    std::vector<std::wstring> options;
    if (cn_to_en) {
        question = target.meaning;
        for (auto& w : pool) options.push_back(w.word);
        answer = target.word;
    } else {
        question = target.word;
        for (auto& w : pool) options.push_back(w.meaning);
        answer = target.meaning;
    }
    m_quizAnswer = answer;
    m_quizAnswerWord = target.word;
    m_quizAnswerMeaning = target.meaning;
    m_quizOptions = options;
    m_quizAnswered = false;

    std::wstring prefix = cn_to_en ? L"🇨🇳" : L"🇬🇧";
    QuizQuestionText().Text(H(prefix + L"  " + question));
    QuizQuestionText().Foreground(brush(255, 99, 102, 241));
    QuizFeedback().Text(H(L""));
    QuizNextBtn().Visibility(Visibility::Collapsed);

    const wchar_t* letters = L"ABCD";
    for (int i = 0; i < 4; ++i) {
        auto b = GetQuizOpt(i);
        if (i < (int)options.size()) {
            b.Content(box_value(H(std::wstring(L"  ") + letters[i] + L".  " + options[i])));
            b.Visibility(Visibility::Visible);
            b.IsEnabled(true);
            b.Background(brush(255, 255, 255, 255));
            b.BorderBrush(brush(20, 0, 0, 0));
            b.Foreground(brush(255, 31, 41, 55));
        } else {
            b.Visibility(Visibility::Collapsed);
        }
    }
}

void MainWindow::OnQuizClick(int idx) {
    if (m_quizAnswered || idx >= (int)m_quizOptions.size()) return;
    auto clicked = m_quizOptions[idx];
    auto answer = m_quizAnswer;
    m_quizAnswered = true;
    bool correct = (clicked == answer);

    if (!correct && m_data->active_source() != L"vocab")
        m_data->add_vocab(m_quizAnswerWord, m_quizAnswerMeaning);
    if (m_data->active_source() == L"vocab") {
        if (correct) m_data->vocab_correct(m_quizAnswerWord);
        else m_data->vocab_wrong(m_quizAnswerWord);
    }
    RefreshVocabCount();

    if (correct) {
        m_statCorrect++;
        QuizFeedback().Text(H(L"✅ 回答正确！"));
        QuizFeedback().Foreground(brush(255, 16, 185, 129));
    } else {
        m_statWrong++;
        QuizFeedback().Text(H(L"❌ 正确答案：" + answer));
        QuizFeedback().Foreground(brush(255, 239, 68, 68));
    }
    UpdateStats();

    for (int i = 0; i < 4; ++i) {
        auto b = GetQuizOpt(i);
        b.IsEnabled(false);
        if (i >= (int)m_quizOptions.size()) continue;
        if (m_quizOptions[i] == answer) {
            b.Background(brush(255, 16, 185, 129));
            b.BorderBrush(brush(255, 16, 185, 129));
            b.Foreground(brush(255, 255, 255, 255));
        } else if (i == idx) {
            b.Background(brush(255, 239, 68, 68));
            b.BorderBrush(brush(255, 239, 68, 68));
            b.Foreground(brush(255, 255, 255, 255));
        }
    }
    QuizNextBtn().Visibility(Visibility::Visible);
    try { QuizNextBtn().Focus(FocusState::Programmatic); } catch (...) {}
}

// ==================== 单词本切换/导入 ====================

void MainWindow::ShowBookMenu() {
    m_bookFlyout = MenuFlyout();
    auto add = [&](const std::wstring& text, std::wstring src) {
        MenuFlyoutItem it;
        it.Text(H(text));
        it.Click([this, src](IInspectable const&, RoutedEventArgs const&){ SwitchSource(src); });
        m_bookFlyout.Items().Append(it);
    };
    add(L"📚 内置单词本 (" + std::to_wstring(m_data->builtin_wb().size()) + L" 词)", L"builtin");
    add(L"📝 生词本 (" + std::to_wstring(m_data->vocab().size()) + L" 词)", L"vocab");
    bool any = false;
    for (const auto& p : m_data->config.word_books) {
        any = true;
        std::wstring name = std::filesystem::path(p).stem().wstring();
        int cnt = 0;
        auto it = m_data->books().find(p);
        if (it != m_data->books().end()) cnt = (int)it->second.size();
        add(L"📖 " + name + L" (" + std::to_wstring(cnt) + L" 词)", p);
    }
    (void)any;
    MenuFlyoutItem imp;
    imp.Text(H(L"➕ 导入辞书..."));
    imp.Click([this](IInspectable const&, RoutedEventArgs const&){ ImportBookDialog(); });
    m_bookFlyout.Items().Append(imp);
    m_bookFlyout.ShowAt(BookBtn());
}

void MainWindow::SwitchSource(const std::wstring& source) {
    m_data->switch_source(source);
    RefreshBookLabel();
    RefreshVocabCount();
    if (m_floating && m_floating->IsVisible()) m_floating->OnSourceChanged();
    StartCurrentMode();
}

void MainWindow::ImportBookDialog() {
    auto path = pick_csv_file();
    if (!path.empty()) ImportBookPath(path);
}

void MainWindow::ImportBookPath(const std::wstring& path) {
    auto [copy_path, count] = m_data->add_book_and_copy(path);
    if (count == 0) {
        show_message(RootGrid().XamlRoot(), L"⚠️", L"无法解析该文件");
        return;
    }
    SwitchSource(copy_path);
    std::wstring name = std::filesystem::path(copy_path).stem().wstring();
    show_message(RootGrid().XamlRoot(), L"📚 导入成功", L"已导入「" + name + L"」（" + std::to_wstring(count) + L" 词）");
}

void MainWindow::RefreshBookLabel() {
    BookBtn().Content(box_value(H(L"📚  " + m_data->get_active_book_name())));
}

void MainWindow::RefreshVocabCount() {
    VocabBtn().Content(box_value(H(L"📝  生词本 " + std::to_wstring(m_data->vocab().size()))));
}

// ==================== 悬浮窗 ====================

void MainWindow::ToggleFloating() {
    if (!m_floating) {
        m_floating = std::make_shared<wf::FloatingWindowHost>(
            m_data,
            [this](const std::wstring& s){ SwitchSource(s); },
            [this]{ ImportBookDialog(); },
            [this]{ RefreshVocabCount(); });
        m_floating->Show();
        m_floating->RefreshContent();
        ApplyFloatingBtnStyle(true);
    } else {
        if (m_floating->IsVisible()) { m_floating->Hide(); ApplyFloatingBtnStyle(false); }
        else { m_floating->Show(); m_floating->RefreshContent(); ApplyFloatingBtnStyle(true); }
    }
}

void MainWindow::ApplyFloatingBtnStyle(bool active) {
    if (active) {
        FloatingBtn().Background(brush(255, 99, 102, 241));
        FloatingBtn().Foreground(brush(255, 255, 255, 255));
    } else {
        FloatingBtn().Background(brush(153, 255, 255, 255));
        FloatingBtn().Foreground(brush(255, 99, 102, 241));
    }
}

void MainWindow::OnFloatingHidden() { ApplyFloatingBtnStyle(false); }

void MainWindow::OpenSettings() {
    m_settings = std::make_shared<wf::SettingsDialogHost>(
        m_data, RootGrid().XamlRoot(),
        [this]{
            RefreshBookLabel();
            RefreshVocabCount();
            if (m_floating) m_floating->ApplySettings();
            StartCurrentMode();
        });
    m_settings->SetOnClosed([this]{ m_settings.reset(); });
    m_settings->Show();
}

// ==================== 更新 UI ====================

void MainWindow::UpdateNavActive() {
    bool sp = (m_mode == L"spelling");
    NavSpellingBtn().Background(sp ? brush(35, 99, 102, 241) : brush(0,0,0,0));
    NavSpellingBtn().Foreground(sp ? brush(255, 99, 102, 241) : brush(255, 107, 114, 128));
    NavSpellingBtn().FontWeight(sp ? Windows::UI::Text::FontWeights::Bold() : Windows::UI::Text::FontWeights::Normal());
    NavQuizBtn().Background(!sp ? brush(35, 99, 102, 241) : brush(0,0,0,0));
    NavQuizBtn().Foreground(!sp ? brush(255, 99, 102, 241) : brush(255, 107, 114, 128));
    NavQuizBtn().FontWeight(!sp ? Windows::UI::Text::FontWeights::Bold() : Windows::UI::Text::FontWeights::Normal());
}

void MainWindow::UpdateStats() {
    StatCorrectText().Text(H(std::to_wstring(m_statCorrect)));
    StatWrongText().Text(H(std::to_wstring(m_statWrong)));
}

void MainWindow::UpdateSourceHint() {
    if (m_mode == L"spelling") {
        PageTitleText().Text(H(L"拼写复习"));
        HintText().Text(H(L"💡 看中文打英文，首错给字母提示，再错计入生词本"));
    } else {
        PageTitleText().Text(H(L"选择做题"));
        HintText().Text(H(L"💡 点击选项作答，答错自动计入生词本"));
    }
}

// ==================== XAML 事件入口 ====================

Button MainWindow::GetQuizOpt(int i) {
    switch (i) {
    case 0: return QuizOpt1Btn();
    case 1: return QuizOpt2Btn();
    case 2: return QuizOpt3Btn();
    default: return QuizOpt4Btn();
    }
}

void MainWindow::NavSpelling_Click(IInspectable const&, RoutedEventArgs const&) { SwitchMode(L"spelling"); }
void MainWindow::NavQuiz_Click(IInspectable const&, RoutedEventArgs const&) { SwitchMode(L"quiz"); }
void MainWindow::Book_Click(IInspectable const&, RoutedEventArgs const&) { ShowBookMenu(); }
void MainWindow::Vocab_Click(IInspectable const&, RoutedEventArgs const&) { SwitchSource(L"vocab"); }
void MainWindow::Floating_Click(IInspectable const&, RoutedEventArgs const&) { ToggleFloating(); }
void MainWindow::Settings_Click(IInspectable const&, RoutedEventArgs const&) { OpenSettings(); }
void MainWindow::SpellForgot_Click(IInspectable const&, RoutedEventArgs const&) {
    if (m_spellingFinished || !m_spellingWord) return;
    OnSpellWrong();
}
void MainWindow::SpellNext_Click(IInspectable const&, RoutedEventArgs const&) { StartSpelling(); }
void MainWindow::QuizOpt_Click(IInspectable const& sender, RoutedEventArgs const&) {
    auto btn = sender.as<Button>();
    if (btn == QuizOpt1Btn()) OnQuizClick(0);
    else if (btn == QuizOpt2Btn()) OnQuizClick(1);
    else if (btn == QuizOpt3Btn()) OnQuizClick(2);
    else OnQuizClick(3);
}
void MainWindow::QuizNext_Click(IInspectable const&, RoutedEventArgs const&) { StartQuiz(); }

} // namespace winrt::WordFloater::implementation
