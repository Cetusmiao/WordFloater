#pragma once
#include "App.g.h"

namespace winrt::WordFloater::implementation
{
    struct App : AppT<App>
    {
        App();

        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const& e);

    private:
        winrt::Microsoft::UI::Xaml::Window m_window{ nullptr };
    };
}

namespace winrt::WordFloater::factory_implementation
{
    struct App : AppT<App, implementation::App>
    {
    };
}
