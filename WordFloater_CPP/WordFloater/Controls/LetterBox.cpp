#include "pch.h"
#include "LetterBox.h"
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Shapes.h>
#include <winrt/Windows.System.h>
#include <cctype>

using namespace winrt;
using namespace Microsoft::UI::Xaml;
using namespace Microsoft::UI::Xaml::Controls;
using namespace Microsoft::UI::Xaml::Media;
using namespace Microsoft::UI::Xaml::Input;
using namespace Windows::System;

namespace wf::ui {

static SolidColorBrush brush(uint8_t a, uint8_t r, uint8_t g, uint8_t b) {
    auto c = Windows::UI::ColorHelper::FromArgb(a, r, g, b);
    return SolidColorBrush(c);
}

LetterBox::LetterBox() {
    m_root = Grid();
    m_root.Height(90.0);
    m_root.HorizontalAlignment(HorizontalAlignment::Center);
    m_root.VerticalAlignment(VerticalAlignment::Center);
    m_root.IsTabStop(true);
    m_root.KeyDown([this](IInspectable const&, KeyRoutedEventArgs const& e){ OnKeyDown(e); });
    // 鼠标点击聚焦
    m_root.PointerPressed([this](IInspectable const&, PointerRoutedEventArgs const&){
        SetFocus();
    });
    m_row = StackPanel();
    m_row.Orientation(Orientation::Horizontal);
    m_row.Spacing((double)kGap);
    m_row.HorizontalAlignment(HorizontalAlignment::Center);
    m_row.VerticalAlignment(VerticalAlignment::Center);
    m_root.Children().Clear();
    m_root.Children().Append(m_row);
}

void LetterBox::SetWord(const std::wstring& word) {
    m_word = word;
    m_inputs.assign(word.empty() ? 0 : word.size(), L"");
    m_locked.clear();
    m_active = word.empty() ? -1 : FirstEditable(0);
    m_enabled = true;
    Rebuild();
    if (!word.empty()) SetFocus();
}

void LetterBox::Rebuild() {
    m_row.Children().Clear();
    m_cells.clear();
    m_letters.clear();
    for (size_t i = 0; i < m_word.size(); ++i) {
        auto tb = TextBlock();
        tb.FontFamily(FontFamily(L"Consolas"));
        tb.FontSize(26.0);
        tb.FontWeight(Windows::UI::Text::FontWeights::Bold());
        tb.TextAlignment(TextAlignment::Center);
        tb.HorizontalAlignment(HorizontalAlignment::Center);
        tb.VerticalAlignment(VerticalAlignment::Center);

        auto b = Border();
        b.Width(kBox); b.Height(kBox);
        b.CornerRadius(CornerRadius{8,8,8,8});
        b.Child(tb);
        b.Padding(Thickness(0));
        m_row.Children().Append(b);
        m_cells.push_back(b);
        m_letters.push_back(tb);
    }
    Refresh();
}

static void set_border(Border const& b, int state) {
    // state: 0 normal, 1 active, 2 locked
    if (state == 1) {
        b.Background(brush(230, 255, 255, 255));
        b.BorderBrush(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255,99,102,241)));
        b.BorderThickness(Thickness(2.5));
    } else if (state == 2) {
        b.Background(brush(40, 99, 102, 241));
        b.BorderBrush(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(255,139,92,246)));
        b.BorderThickness(Thickness(1.5));
    } else {
        b.Background(brush(180, 255, 255, 255));
        b.BorderBrush(SolidColorBrush(Windows::UI::ColorHelper::FromArgb(20, 0, 0, 0)));
        b.BorderThickness(Thickness(1.5));
    }
}

void LetterBox::Refresh() {
    for (size_t i = 0; i < m_word.size(); ++i) {
        bool locked = m_locked.count((int)i) > 0;
        bool active = ((int)i == m_active) && m_enabled && !locked;
        set_border(m_cells[i], locked ? 2 : (active ? 1 : 0));
        const std::wstring& val = m_inputs[i];
        if (!val.empty()) {
            m_letters[i].Text(val);
            m_letters[i].Foreground(locked ? brush(255,99,102,241) : brush(255,31,41,55));
        } else {
            m_letters[i].Text(L"_");
            m_letters[i].Foreground(brush(255,156,163,175));
        }
    }
}

int LetterBox::FirstEditable(int start) const {
    for (int i = std::max(start, 0); i < (int)m_word.size(); ++i)
        if (m_locked.count(i) == 0) return i;
    return m_word.empty() ? -1 : (int)m_word.size() - 1;
}

void LetterBox::RevealLetter(int pos) {
    if (pos < 0 || pos >= (int)m_word.size()) return;
    m_inputs[pos] = std::wstring(1, (wchar_t)std::towupper(m_word[pos]));
    m_locked.insert(pos);
    if (m_active == pos) m_active = FirstEditable(pos + 1);
    Refresh();
}

void LetterBox::RevealAll() {
    for (size_t i = 0; i < m_word.size(); ++i) {
        m_inputs[i] = std::wstring(1, (wchar_t)std::towupper(m_word[i]));
        m_locked.insert((int)i);
    }
    m_active = -1;
    Refresh();
}

void LetterBox::ClearUnlocked() {
    for (size_t i = 0; i < m_word.size(); ++i)
        if (m_locked.count((int)i) == 0) m_inputs[i].clear();
    m_active = FirstEditable(0);
    Refresh();
    SetFocus();
}

void LetterBox::ResetEmpty() {
    m_word.clear();
    m_inputs.clear();
    m_locked.clear();
    m_active = -1;
    m_row.Children().Clear();
    m_cells.clear();
    m_letters.clear();
}

std::wstring LetterBox::GetText() const {
    std::wstring s;
    for (const auto& c : m_inputs) s += c;
    // 转小写
    for (auto& c : s) c = (wchar_t)std::towlower(c);
    return s;
}

bool LetterBox::IsComplete() const {
    if (m_word.empty()) return false;
    for (const auto& c : m_inputs) if (c.empty()) return false;
    return true;
}

void LetterBox::SetEnabled(bool enabled) {
    m_enabled = enabled;
    Refresh();
}

void LetterBox::SetFocus() {
    try {
        FocusManager::TryFocusAsync(m_root, FocusState::Programmatic);
    } catch (...) {}
}

void LetterBox::OnKeyDown(KeyRoutedEventArgs const& e) {
    if (m_word.empty() || !m_enabled) { e.Handled(false); return; }
    auto key = e.Key();
    if (key == VirtualKey::Enter) {
        if (IsComplete() && Submitted) Submitted();
        e.Handled(true); return;
    }
    if (key == VirtualKey::Back) {
        if (m_active < 0 || m_locked.count(m_active)) { e.Handled(true); return; }
        if (!m_inputs[m_active].empty()) m_inputs[m_active].clear();
        else {
            int prev = m_active - 1;
            while (prev >= 0 && m_locked.count(prev)) --prev;
            if (prev >= 0) { m_active = prev; m_inputs[m_active].clear(); }
        }
        Refresh(); e.Handled(true); return;
    }
    if (key == VirtualKey::Left) {
        int prev = m_active - 1;
        while (prev >= 0 && m_locked.count(prev)) --prev;
        if (prev >= 0) { m_active = prev; Refresh(); }
        e.Handled(true); return;
    }
    if (key == VirtualKey::Right) {
        int nxt = m_active + 1;
        while (nxt < (int)m_word.size() && m_locked.count(nxt)) ++nxt;
        if (nxt < (int)m_word.size()) { m_active = nxt; Refresh(); }
        e.Handled(true); return;
    }
    // 字母输入
    int kv = (int)key;
    if (kv >= (int)VirtualKey::A && kv <= (int)VirtualKey::Z) {
        wchar_t ch = (wchar_t)(L'A' + (kv - (int)VirtualKey::A));
        if (m_active >= 0 && m_active < (int)m_word.size() && m_locked.count(m_active) == 0) {
            m_inputs[m_active] = std::wstring(1, ch);
            m_active = FirstEditable(m_active + 1);
            Refresh();
            if (IsComplete() && Submitted) Submitted();
        }
        e.Handled(true); return;
    }
    e.Handled(false);
}

} // namespace wf::ui
