#pragma once
#include "MainWindow.g.h"
#include <memory>
#include <optional>
#include "../../Controls/LetterBox.h"
#include "../../Data/WordData.h"
#include "FloatingWindow.h"
#include "SettingsDialog.h"

namespace winrt::WordFloater::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        // ---- XAML 事件处理（签名需与 XAML Click 一致）----
        void NavSpelling_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void NavQuiz_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Book_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Vocab_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Floating_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void Settings_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void SpellForgot_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void SpellNext_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void QuizOpt_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);
        void QuizNext_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

        // ---- 暴露给悬浮窗/设置弹窗的逻辑接口 ----
        void SwitchSource(const std::wstring& source);
        void ImportBookDialog();
        void ImportBookPath(const std::wstring& path);
        void RefreshBookLabel();
        void RefreshVocabCount();
        void OnFloatingHidden();
        void OpenSettings();
        void StartCurrentMode();
        std::shared_ptr<wf::WordData> Data() const { return m_data; }

    private:
        void SetupChrome();           // 自定义标题栏 + 窗口大小/居中
        void SwitchMode(const std::wstring& mode);

        // 拼写
        void StartSpelling();
        void OnSpellSubmit();
        void OnSpellCorrect();
        void OnSpellWrong();
        void FinishSpellWord();

        // 选择题
        void StartQuiz();
        void OnQuizClick(int idx);

        void UpdateNavActive();
        void UpdateStats();
        void UpdateSourceHint();
        void ShowBookMenu();
        void ToggleFloating();
        void ApplyFloatingBtnStyle(bool active);
        winrt::Microsoft::UI::Xaml::Controls::Button GetQuizOpt(int i);

        std::shared_ptr<wf::WordData> m_data;
        std::unique_ptr<wf::ui::LetterBox> m_letter;
        winrt::Microsoft::UI::Xaml::Controls::MenuFlyout m_bookFlyout{ nullptr };

        std::shared_ptr<wf::FloatingWindowHost> m_floating;
        std::shared_ptr<wf::SettingsDialogHost> m_settings;

        std::wstring m_mode = L"spelling";
        // 拼写状态
        std::optional<wf::WordPair> m_spellingWord;
        int m_spellingAttempts = 0;
        bool m_spellingFinished = false;
        // 选择题状态
        std::wstring m_quizAnswer;
        std::wstring m_quizAnswerWord;
        std::wstring m_quizAnswerMeaning;
        std::vector<std::wstring> m_quizOptions;
        bool m_quizAnswered = false;
        int m_statCorrect = 0;
        int m_statWrong = 0;
    };
}

namespace winrt::WordFloater::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
