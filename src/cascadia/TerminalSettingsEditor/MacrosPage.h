// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include "MacrosPage.g.h"

namespace winrt::Microsoft::Terminal::Settings::Editor::implementation
{
    struct MacrosPage : MacrosPageT<MacrosPage>
    {
        MacrosPage();
        void OnNavigatedTo(const Windows::UI::Xaml::Navigation::NavigationEventArgs& args);
        bool ApplyPendingEdit();
        void Add_Click(const IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void Edit_Click(const IInspectable& sender, const Windows::UI::Xaml::RoutedEventArgs&);
        void Delete_Click(const IInspectable& sender, const Windows::UI::Xaml::RoutedEventArgs&);
        void Apply_Click(const IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void Cancel_Click(const IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void Insert_Click(const IInspectable& sender, const Windows::UI::Xaml::RoutedEventArgs&);

    private:
        Model::GlobalAppSettings _settings{ nullptr };
        std::vector<Model::MacroDefinition> _definitions;
        size_t _index{};
        void _refresh();
        void _edit(size_t index);
        void _closeEditor();
        void _commit();
        size_t _indexOfRow(const IInspectable& sender) const;
    };
}

namespace winrt::Microsoft::Terminal::Settings::Editor::factory_implementation
{
    BASIC_FACTORY(MacrosPage);
}
