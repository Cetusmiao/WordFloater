#include "pch.h"
#include "App.xaml.h"
#include "Views/MainWindow.xaml.h"

namespace winrt::WordFloater::implementation
{
    App::App()
    {
        InitializeComponent();
    }

    void App::OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&)
    {
        m_window = winrt::make<WordFloater::MainWindow>();
        m_window.Activate();
    }
}
