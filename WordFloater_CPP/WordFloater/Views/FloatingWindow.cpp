#include "pch.h"
#include "FloatingWindow.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Interop.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Controls::Primitives;
using namespace Microsoft::UI::Xaml::Media;
using namespace Windows::UI;

namespace {

inline hstring H(const std::wstring& s){ return hstring(s); }
inline SolidColorBrush brush(uint8_t a, uint8_t r, uint8_t g, uint8_t b){
    return SolidColorBrush(ColorHelper::FromArgb(a, r, g, b));
}

} // namespace

namespace wf {

FloatingWindowHost::FloatingWindowHost(std::shared_ptr<WordData> data,
                                        OnSwitchSource on_switch,
                                        OnImportBook on_import,
                                        OnRefreshVocab on_refresh)
    : m_data(std::move(data))
    , m_on_switch(std::move(on_switch))
    , m_on_import(std::move(on_import))
    , m_on_refresh(std::move(on_refresh))
{
    m_timerIntervalSec = m_data->config.refresh_interval;
    m_wordsPerPage = m_data->config.words_per_page;
    m_fontSize = m_data->config.font_size;
    m_opacity = m_data->config.opacity;
    m_seconds = m_timerIntervalSec;
    BuildUI();
}

FloatingWindowHost::~FloatingWindowHost() {
    try { if (m_timer) m_timer.Stop(); } catch (...) {}
    try { if (m_countdownTimer) m_countdownTimer.Stop(); } catch (...) {}
}

void FloatingWindowHost::BuildUI() {
    m_window = Window();
    m_window.Title(H(L"📖 随机背单词"));
    try {
        auto aw = m_window.AppWindow();
        aw.Resize({520, 480});
        aw.SetAlwaysOnTop(true);
    } catch (...) {}

    auto root = Grid();
    int alpha = (int)(m_opacity * 230);
    root.Background(brush((uint8_t)alpha, 45, 55, 72));
    root.Padding(Thickness(10));
    root.RowDefinitions().Append(RowDefinition{ GridLength{1, GridUnitType::Star} });
    root.RowDefinitions().Append(RowDefinition{ GridLength{1, GridUnitType::Auto} });

    // 单词气泡
    auto bubble = Border();
    bubble.Background(brush((uint8_t)(m_opacity * 220), 255, 255, 255));
    bubble.CornerRadius(CornerRadius{16,16,16,16});
    bubble.Padding(Thickness(14, 10, 14, 10));
    bubble.Margin(Thickness(0, 0, 0, 8));
    Grid::SetRow(bubble, 0);

    auto scroll = ScrollViewer();
    scroll.VerticalScrollBarVisibility(ScrollBarVisibility::Auto);
    m_rowsHost = StackPanel();
    m_rowsHost.Spacing(2.0);
    scroll.Content(m_rowsHost);
    bubble.Child(scroll);
    root.Children().Append(bubble);

    // 底栏
    auto bottom = Grid();
    Grid::SetRow(bottom, 1);
    bottom.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Star} });
    bottom.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Auto} });
    bottom.Background(brush(180, 45, 55, 72));
    bottom.Padding(Thickness(12, 6, 12, 6));
    bottom.CornerRadius(CornerRadius{10,10,10,10});

    m_countdownText = TextBlock();
    m_countdownText.Text(H(L"⏱️ " + std::to_wstring(m_seconds) + L"秒后刷新"));
    m_countdownText.Foreground(brush(220, 255, 255, 255));
    m_countdownText.FontSize(13.0);
    m_countdownText.VerticalAlignment(VerticalAlignment::Center);
    Grid::SetColumn(m_countdownText, 0);
    bottom.Children().Append(m_countdownText);

    m_bookBtn = Button();
    m_bookBtn.Content(box_value(H(L"📚 " + m_data->get_active_book_name())));
    m_bookBtn.Background(brush(40, 255, 255, 255));
    m_bookBtn.Foreground(brush(230, 255, 255, 255));
    m_bookBtn.CornerRadius(CornerRadius{10,10,10,10});
    m_bookBtn.Padding(Thickness(10, 4, 10, 4));
    m_bookBtn.FontSize(12.0);
    m_bookBtn.Click([this](auto&&, auto&&){ ShowBookMenu(); });
    Grid::SetColumn(m_bookBtn, 1);
    bottom.Children().Append(m_bookBtn);

    root.Children().Append(bottom);
    m_window.Content(root);

    // 窗口关闭 → 通知主窗口更新按钮状态
    m_window.Closed([this](auto&&, auto&&){
        m_visible = false;
        try { if (m_timer) m_timer.Stop(); } catch (...) {}
        try { if (m_countdownTimer) m_countdownTimer.Stop(); } catch (...) {}
    });
}

void FloatingWindowHost::RebuildRows() {
    m_rowsHost.Children().Clear();
    int n = m_wordsPerPage;
    for (int i = 0; i < n; ++i) {
        if (i >= (int)m_current.size()) break;
        const auto& w = m_current[i];
        auto row = Grid();
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Star} });
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{2, GridUnitType::Star} });
        row.Padding(Thickness(6, 4));
        row.CornerRadius(CornerRadius{8,8,8,8});

        auto wTb = TextBlock();
        wTb.Text(H(w.word));
        wTb.FontSize((double)m_fontSize);
        wTb.FontWeight(Windows::UI::Text::FontWeights::Bold());
        wTb.Foreground(brush(255, 99, 102, 241));
        wTb.TextTrimming(TextTrimming::CharacterEllipsis);
        wTb.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(wTb, 0);

        auto mTb = TextBlock();
        mTb.Text(H(w.meaning));
        mTb.FontSize(std::max(m_fontSize - 4, 10));
        mTb.Foreground(brush(255, 113, 128, 150));
        mTb.TextTrimming(TextTrimming::CharacterEllipsis);
        mTb.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(mTb, 1);

        row.Children().Append(wTb);
        row.Children().Append(mTb);

        // 点击该行加入生词本（非生词本源时）
        auto weak = std::weak_ptr<WordData>(m_data);
        std::wstring word = w.word, meaning = w.meaning;
        row.PointerPressed([this, word, meaning](auto&&, PointerRoutedEventArgs const&){
            if (m_data->active_source() != L"vocab") {
                m_data->add_vocab(word, meaning);
                if (m_on_refresh) m_on_refresh();
            }
        });
        m_rowsHost.Children().Append(row);

        if (i < n - 1) {
            auto sep = Border();
            sep.Height(1.0);
            sep.Background(brush(20, 0, 0, 0));
            m_rowsHost.Children().Append(sep);
        }
    }
}

void FloatingWindowHost::RefreshContent() {
    m_seconds = m_timerIntervalSec;
    m_current = m_data->get_random_words(m_wordsPerPage);
    RebuildRows();
}

void FloatingWindowHost::StartTimer() {
    m_timer = Dispatching::DispatcherTimer();
    m_timer.Interval(std::chrono::seconds(m_timerIntervalSec));
    m_timer.Tick([this](auto&&, auto&&){ RefreshContent(); });
    m_timer.Start();

    m_countdownTimer = Dispatching::DispatcherTimer();
    m_countdownTimer.Interval(std::chrono::seconds(1));
    m_countdownTimer.Tick([this](auto&&, auto&&){
        m_seconds -= 1;
        if (m_seconds <= 0) m_seconds = m_timerIntervalSec;
        if (m_countdownText) m_countdownText.Text(H(L"⏱️ " + std::to_wstring(m_seconds) + L"秒后刷新"));
    });
    m_countdownTimer.Start();
}

void FloatingWindowHost::Show() {
    m_window.Activate();
    m_window.Show();
    m_visible = true;
    if (!m_timer) StartTimer();
    else { m_timer.Start(); m_countdownTimer.Start(); }
    RefreshContent();
}

void FloatingWindowHost::Hide() {
    try { m_window.Hide(); } catch (...) {}
    m_visible = false;
    try { if (m_timer) m_timer.Stop(); } catch (...) {}
    try { if (m_countdownTimer) m_countdownTimer.Stop(); } catch (...) {}
}

void FloatingWindowHost::OnSourceChanged() {
    if (m_bookBtn) m_bookBtn.Content(box_value(H(L"📚 " + m_data->get_active_book_name())));
    RefreshContent();
}

void FloatingWindowHost::ApplySettings() {
    m_timerIntervalSec = m_data->config.refresh_interval;
    m_wordsPerPage = m_data->config.words_per_page;
    m_fontSize = m_data->config.font_size;
    m_opacity = m_data->config.opacity;
    m_seconds = m_timerIntervalSec;
    if (m_timer) m_timer.Interval(std::chrono::seconds(m_timerIntervalSec));
    RefreshContent();
    if (m_bookBtn) m_bookBtn.Content(box_value(H(L"📚 " + m_data->get_active_book_name())));
}

void FloatingWindowHost::OnClose() {
    m_visible = false;
    if (m_on_refresh) m_on_refresh();
}

void FloatingWindowHost::ShowBookMenu() {
    auto flyout = MenuFlyout();
    auto add = [&](const std::wstring& text, std::wstring src){
        MenuFlyoutItem it;
        it.Text(H(text));
        it.Click([this, src](auto&&, auto&&){ if (m_on_switch) m_on_switch(src); });
        flyout.Items().Append(it);
    };
    add(L"📚 内置单词本 (" + std::to_wstring(m_data->builtin_wb().size()) + L" 词)", L"builtin");
    add(L"📝 生词本 (" + std::to_wstring(m_data->vocab().size()) + L" 词)", L"vocab");
    for (const auto& p : m_data->config.word_books) {
        std::wstring name = std::filesystem::path(p).stem().wstring();
        int cnt = 0;
        auto it = m_data->books().find(p);
        if (it != m_data->books().end()) cnt = (int)it->second.size();
        add(L"📖 " + name + L" (" + std::to_wstring(cnt) + L" 词)", p);
    }
    MenuFlyoutItem imp;
    imp.Text(H(L"➕ 导入辞书..."));
    imp.Click([this](auto&&, auto&&){ if (m_on_import) m_on_import(); });
    flyout.Items().Append(imp);
    try { flyout.ShowAt(m_bookBtn); } catch (...) {}
}

} // namespace wf
