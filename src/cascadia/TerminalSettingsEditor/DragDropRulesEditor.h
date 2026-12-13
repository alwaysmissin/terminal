// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include "DragDropRuleRow.g.h"
#include "DragDropRulesEditor.g.h"

namespace winrt::Microsoft::Terminal::Settings::Editor::implementation
{
    struct DragDropRuleRow : DragDropRuleRowT<DragDropRuleRow>
    {
        DragDropRuleRow(const Control::DragDropRule& rule);

        hstring SourceLabel() const;
        hstring Pattern() const;
        hstring Replacement() const;
        hstring OutputLabel() const;

    private:
        Control::DragDropRule _rule;
    };

    struct DragDropRulesEditor : DragDropRulesEditorT<DragDropRulesEditor>
    {
        using RuleList = Windows::Foundation::Collections::IVectorView<Control::DragDropRule>;
        using RulesChangedHandler = Windows::Foundation::TypedEventHandler<Editor::DragDropRulesEditor, Windows::Foundation::IInspectable>;

        DragDropRulesEditor();

        RuleList Rules() const;
        void Rules(const RuleList& rules);
        winrt::event_token RulesChanged(const RulesChangedHandler& handler);
        void RulesChanged(const winrt::event_token& token) noexcept;

        void RulesList_SelectionChanged(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::Controls::SelectionChangedEventArgs&);
        void Add_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void Edit_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void Delete_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void MoveUp_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void MoveDown_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void InsertTemplate_Click(const Windows::Foundation::IInspectable& sender, const Windows::UI::Xaml::RoutedEventArgs&);
        void Apply_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);
        void Cancel_Click(const Windows::Foundation::IInspectable&, const Windows::UI::Xaml::RoutedEventArgs&);

    private:
        RuleList _rules{ nullptr };
        int32_t _editIndex{ -1 };
        hstring _originalPatternText;
        hstring _originalReplacementText;
        winrt::event<RulesChangedHandler> _rulesChanged;

        std::vector<Control::DragDropRule> _copyRules() const;
        void _updateButtons();
        void _commitRules(std::vector<Control::DragDropRule> rules, int32_t selectedIndex);
        void _moveRule(int32_t offset);
        void _editRule(int32_t index);
        void _closeForm();
        bool _validateRule();
    };
}

namespace winrt::Microsoft::Terminal::Settings::Editor::factory_implementation
{
    BASIC_FACTORY(DragDropRuleRow);
    BASIC_FACTORY(DragDropRulesEditor);
}
