#pragma once
#include <memory>
#include <functional>
#include <string>

#include <winrt/Microsoft.UI.Xaml.Window.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include "../Data/WordData.h"

namespace wf {

// 设置弹窗（程序式 ContentDialog）：基本设置 + 不透明度 + 内置/生词本管理。
class SettingsDialogHost {
public:
    using OnApply = std::function<void()>;

    SettingsDialogHost(std::shared_ptr<WordData> data,
                       winrt::Microsoft::UI::Xaml::XamlRoot root,
                       OnApply on_apply);

    void Show();
    void SetOnClosed(std::function<void()> cb) { m_onClosed = std::move(cb); }

private:
    void BuildUI();
    void RefreshWbList();
    void RefreshVocabList();
    winrt::Microsoft::UI::Xaml::Controls::Button MakeBtn(const std::wstring& text,
                                                          winrt::Microsoft::UI::Xaml::Media::Brush bg);
    void OnAddWb();
    void OnDelWb();
    void OnDelVocab();
    void OnSave();

    std::shared_ptr<WordData> m_data;
    OnApply m_onApply;
    winrt::Microsoft::UI::Xaml::XamlRoot m_root{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ContentDialog m_dialog{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::NumberBox m_intervalBox{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::NumberBox m_fontBox{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::NumberBox m_countBox{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Slider m_opacitySlider{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ListView m_wbList{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::ListView m_vocabList{ nullptr };
    std::function<void()> m_onClosed;
};

} // namespace wf
