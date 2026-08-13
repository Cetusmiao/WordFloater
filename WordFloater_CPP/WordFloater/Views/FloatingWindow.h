#pragma once
#include <memory>
#include <functional>
#include <vector>
#include <string>

#include <winrt/Microsoft.UI.Xaml.Window.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Dispatching.h>
#include "../Data/WordData.h"

namespace wf {

// 刷词悬浮窗宿主：程序式构建一个置顶 WinUI Window。
// 仅刷词模式；书本切换/导入/统计回写通过回调委托给主窗口。
class FloatingWindowHost {
public:
    using OnSwitchSource = std::function<void(const std::wstring&)>;
    using OnImportBook   = std::function<void()>;
    using OnRefreshVocab = std::function<void()>;

    FloatingWindowHost(std::shared_ptr<WordData> data,
                        OnSwitchSource on_switch,
                        OnImportBook on_import,
                        OnRefreshVocab on_refresh);
    ~FloatingWindowHost();

    void Show();
    void Hide();
    bool IsVisible() const { return m_visible; }
    void RefreshContent();
    void ApplySettings();        // 设置变更后应用
    void OnSourceChanged();
    void OnClose();              // 用户点关闭

    winrt::Microsoft::UI::Xaml::Window Window() const { return m_window; }

private:
    void BuildUI();
    void RebuildRows();
    void StartTimer();
    void OnTick();
    void ShowBookMenu();

    std::shared_ptr<WordData> m_data;
    OnSwitchSource m_on_switch;
    OnImportBook   m_on_import;
    OnRefreshVocab m_on_refresh;

    winrt::Microsoft::UI::Xaml::Window m_window{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_rowsHost{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_countdownText{ nullptr };
    winrt::Microsoft::UI::Xaml::Controls::Button m_bookBtn{ nullptr };
    winrt::Microsoft::UI::Xaml::Dispatching::DispatcherTimer m_timer{ nullptr };
    winrt::Microsoft::UI::Xaml::Dispatching::DispatcherTimer m_countdownTimer{ nullptr };

    int m_timerIntervalSec = 5;
    int m_seconds = 5;
    int m_wordsPerPage = 5;
    int m_fontSize = 16;
    double m_opacity = 0.85;
    bool m_visible = false;
    std::vector<WordPair> m_current;
};

} // namespace wf
