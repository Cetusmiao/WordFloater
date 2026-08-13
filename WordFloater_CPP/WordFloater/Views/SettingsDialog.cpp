#include "pch.h"
#include "SettingsDialog.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;
using namespace Windows::UI;

namespace {

inline hstring H(const std::wstring& s){ return hstring(s); }
inline SolidColorBrush brush(uint8_t a, uint8_t r, uint8_t g, uint8_t b){
    return SolidColorBrush(ColorHelper::FromArgb(a, r, g, b));
}
inline SolidColorBrush brush(uint8_t r, uint8_t g, uint8_t b){ return brush(255, r, g, b); }

std::wstring parse_word(const std::wstring& item) {
    auto pos = item.find(L"  —  ");
    if (pos == std::wstring::npos) return item;
    return item.substr(0, pos);
}

} // namespace

namespace wf {

SettingsDialogHost::SettingsDialogHost(std::shared_ptr<WordData> data,
                                       XamlRoot root, OnApply on_apply)
    : m_data(std::move(data)), m_onApply(std::move(on_apply)), m_root(root) {}

Button SettingsDialogHost::MakeBtn(const std::wstring& text, Brush bg) {
    Button b;
    b.Content(box_value(H(text)));
    b.Background(bg);
    b.Foreground(brush(255, 255, 255, 255));
    b.CornerRadius(CornerRadius{6,6,6,6});
    b.Padding(Thickness(12, 6, 12, 6));
    b.FontSize(13.0);
    return b;
}

void SettingsDialogHost::BuildUI() {
    auto panel = StackPanel();
    panel.Spacing(8.0);
    panel.Padding(Thickness(0, 8, 0, 0));

    auto cfg = m_data->config;

    auto numRow = [&](const std::wstring& label, double val, double mn, double mx, NumberBox& out) {
        auto row = Grid();
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Star} });
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Auto} });
        auto tb = TextBlock();
        tb.Text(H(label));
        tb.FontSize(14.0);
        tb.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(tb, 0);
        row.Children().Append(tb);
        auto nb = NumberBox();
        nb.Value(val);
        nb.Minimum(mn); nb.Maximum(mx);
        nb.SpinButtonPlacement(NumberBoxSpinButtonPlacement::Compact);
        nb.Width(120.0);
        Grid::SetColumn(nb, 1);
        row.Children().Append(nb);
        panel.Children().Append(row);
        out = nb;
    };

    numRow(L"⏱️ 悬浮窗刷新间隔（秒）", cfg.refresh_interval, 1, 60, m_intervalBox);
    numRow(L"🔤 悬浮窗字体大小", cfg.font_size, 12, 28, m_fontBox);
    numRow(L"📊 悬浮窗每页显示个数", cfg.words_per_page, 3, 10, m_countBox);

    // 不透明度
    {
        auto row = Grid();
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Star} });
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{2, GridUnitType::Star} });
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Auto} });
        auto tb = TextBlock();
        tb.Text(H(L"🔆 悬浮窗不透明度"));
        tb.FontSize(14.0); tb.VerticalAlignment(VerticalAlignment::Center);
        Grid::SetColumn(tb, 0); row.Children().Append(tb);
        m_opacitySlider = Slider();
        m_opacitySlider.Minimum(40); m_opacitySlider.Maximum(100);
        m_opacitySlider.Value(cfg.opacity * 100.0);
        Grid::SetColumn(m_opacitySlider, 1); row.Children().Append(m_opacitySlider);
        auto val = TextBlock();
        val.Text(H(std::to_wstring((int)(cfg.opacity * 100)) + L"%"));
        val.FontSize(12.0); val.VerticalAlignment(VerticalAlignment::Center);
        val.Width(40.0);
        Grid::SetColumn(val, 2); row.Children().Append(val);
        m_opacitySlider.ValueChanged([val](auto&&, RangeBaseValueChangedEventArgs const& e){
            val.Text(H(std::to_wstring((int)e.NewValue()) + L"%"));
        });
        panel.Children().Append(row);
    }

    // 分隔
    auto sep1 = Border();
    sep1.Height(1.0); sep1.Background(brush(255, 226, 232, 240));
    sep1.Margin(Thickness(0, 4)); panel.Children().Append(sep1);

    // 内置单词本
    auto wbHeader = TextBlock();
    wbHeader.Text(H(L"📚 内置单词本管理"));
    wbHeader.FontSize(15.0); wbHeader.FontWeight(Windows::UI::Text::FontWeights::Bold());
    panel.Children().Append(wbHeader);

    // 添加输入行
    {
        auto row = Grid();
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Star} });
        row.ColumnDefinitions().Append(ColumnDefinition{ GridLength{1, GridUnitType::Auto} });
        auto input = TextBox();
        input.PlaceholderText(H(L"单词,释义"));
        Grid::SetColumn(input, 0); row.Children().Append(input);
        auto addBtn = MakeBtn(L"➕ 添加", brush(255, 16, 185, 129));
        addBtn.Click([this, input](auto&&, auto&&){
            auto txt = std::wstring(input.Text());
            auto pos = txt.find(L',');
            if (pos == std::wstring::npos) return;
            std::wstring w = txt.substr(0, pos);
            std::wstring m = txt.substr(pos + 1);
            // 去首尾空格
            auto tr = [](std::wstring s){
                size_t a = s.find_first_not_of(L" \t");
                size_t b = s.find_last_not_of(L" \t");
                if (a == std::wstring::npos) return std::wstring();
                return s.substr(a, b - a + 1);
            };
            w = tr(w); m = tr(m);
            if (!w.empty() && !m.empty()) { m_data->add_builtin_word(w, m); RefreshWbList(); input.Text(H(L"")); }
        });
        Grid::SetColumn(addBtn, 1); row.Children().Append(addBtn);
        panel.Children().Append(row);
    }

    m_wbList = ListView();
    m_wbList.SelectionMode(SelectionMode::Extended);
    m_wbList.MaxHeight(180.0);
    m_wbList.BorderBrush(brush(255, 226, 232, 240));
    m_wbList.BorderThickness(Thickness(1));
    m_wbList.CornerRadius(CornerRadius{6,6,6,6});
    m_wbList.FontSize(13.0);
    panel.Children().Append(m_wbList);

    {
        auto row = StackPanel();
        row.Orientation(Orientation::Horizontal);
        row.Spacing(6.0);
        auto del = MakeBtn(L"🗑️ 删除选中", brush(255, 252, 129, 129));
        del.Click([this](auto&&, auto&&){
            auto sel = m_wbList.SelectedItems();
            std::vector<std::wstring> words;
            for (auto v : sel) words.push_back(parse_word(std::wstring(unbox_value<hstring>(v))));
            if (!words.empty()) { m_data->batch_delete_builtin_words(words); RefreshWbList(); }
        });
        row.Children().Append(del);
        panel.Children().Append(row);
    }

    auto sep2 = Border();
    sep2.Height(1.0); sep2.Background(brush(255, 226, 232, 240));
    sep2.Margin(Thickness(0, 4)); panel.Children().Append(sep2);

    // 生词本
    auto vocabHeader = TextBlock();
    vocabHeader.Text(H(L"📝 生词本管理"));
    vocabHeader.FontSize(15.0); vocabHeader.FontWeight(Windows::UI::Text::FontWeights::Bold());
    panel.Children().Append(vocabHeader);

    m_vocabList = ListView();
    m_vocabList.SelectionMode(SelectionMode::Extended);
    m_vocabList.MaxHeight(180.0);
    m_vocabList.BorderBrush(brush(255, 226, 232, 240));
    m_vocabList.BorderThickness(Thickness(1));
    m_vocabList.CornerRadius(CornerRadius{6,6,6,6});
    m_vocabList.FontSize(13.0);
    panel.Children().Append(m_vocabList);

    {
        auto row = StackPanel();
        row.Orientation(Orientation::Horizontal);
        row.Spacing(6.0);
        auto del = MakeBtn(L"🗑️ 删除选中", brush(255, 252, 129, 129));
        del.Click([this](auto&&, auto&&){
            auto sel = m_vocabList.SelectedItems();
            std::vector<std::wstring> words;
            for (auto v : sel) words.push_back(parse_word(std::wstring(unbox_value<hstring>(v))));
            if (!words.empty()) { m_data->batch_delete_vocab_words(words); RefreshVocabList(); }
        });
        row.Children().Append(del);
        panel.Children().Append(row);
    }

    m_dialog = ContentDialog();
    m_dialog.XamlRoot(m_root);
    m_dialog.Title(box_value(H(L"⚙️ 设置")));
    m_dialog.Content(panel);
    m_dialog.PrimaryButtonText(H(L"保存"));
    m_dialog.CloseButtonText(H(L"取消"));
    m_dialog.DefaultButton(ContentDialogButton::Primary);
    m_dialog.PrimaryButtonClick([this](auto&&, auto&&){ OnSave(); });
    m_dialog.Closed([this](auto&&, auto&&){ if (m_onClosed) m_onClosed(); });
}

void SettingsDialogHost::RefreshWbList() {
    m_wbList.Items().Clear();
    for (const auto& w : m_data->builtin_wb())
        m_wbList.Items().Append(box_value(H(w.word + L"  —  " + w.meaning)));
}
void SettingsDialogHost::RefreshVocabList() {
    m_vocabList.Items().Clear();
    for (const auto& v : m_data->vocab()) {
        int stars = std::min(v.proficiency, 5);
        std::wstring s(stars, L'⭐');
        m_vocabList.Items().Append(box_value(H(v.word + L"  —  " + v.meaning + L"  (" + s + L" " + std::to_wstring(v.proficiency) + L")")));
    }
}

void SettingsDialogHost::OnSave() {
    auto& cfg = m_data->config;
    cfg.refresh_interval = (int)m_intervalBox.Value();
    cfg.font_size = (int)m_fontBox.Value();
    cfg.words_per_page = (int)m_countBox.Value();
    cfg.opacity = m_opacitySlider.Value() / 100.0;
    save_config(cfg);
    if (m_onApply) m_onApply();
}

void SettingsDialogHost::Show() {
    BuildUI();
    RefreshWbList();
    RefreshVocabList();
    m_dialog.ShowAsync();
}

} // namespace wf
