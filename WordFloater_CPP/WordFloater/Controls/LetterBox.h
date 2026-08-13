#pragma once
#include <string>
#include <vector>
#include <unordered_set>
#include <functional>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>

namespace wf::ui {

// 字母格子答题控件（移植自 PyQt LetterBoxWidget）
// 程序式构建：横向排布的字母格子，未填显示下划线，已揭示字母锁定。
class LetterBox {
public:
    LetterBox();

    // 返回根容器，加入父面板
    winrt::Microsoft::UI::Xaml::Controls::ContentControl Root() const { return m_root; }

    void SetWord(const std::wstring& word);
    void RevealLetter(int pos);
    void RevealAll();
    void ClearUnlocked();
    void ResetEmpty();
    void SetEnabled(bool enabled);
    void SetFocus();

    std::wstring GetText() const;
    bool IsComplete() const;
    bool IsLocked(int pos) const { return m_locked.count(pos) > 0; }

    // 填满或按回车时触发
    std::function<void()> Submitted;

    void OnKeyDown(winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& e);

private:
    void Rebuild();
    void Refresh();
    int  FirstEditable(int start) const;

    winrt::Microsoft::UI::Xaml::Controls::ContentControl m_root{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_row{ nullptr };
    std::vector<winrt::Microsoft::UI::Xaml::Controls::Border> m_cells;
    std::vector<winrt::Microsoft::UI::Xaml::Controls::TextBlock> m_letters;

    std::wstring m_word;
    std::vector<std::wstring> m_inputs; // 单字符或空
    std::unordered_set<int> m_locked;
    int m_active = -1;
    bool m_enabled = true;
    static constexpr int kBox = 52;
    static constexpr int kGap = 10;
};

} // namespace wf::ui
