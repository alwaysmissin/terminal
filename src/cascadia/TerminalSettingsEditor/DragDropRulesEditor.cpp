// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#include "pch.h"
#include "DragDropRulesEditor.h"
#include "DragDropRuleRow.g.cpp"
#include "DragDropRulesEditor.g.cpp"

#include "../inc/DragDropReplacement.h"
#include <til/regex.h>

using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;

namespace winrt::Microsoft::Terminal::Settings::Editor::implementation
{
    DragDropRuleRow::DragDropRuleRow(const Control::DragDropRule& rule) :
        _rule{ rule }
    {
    }

    hstring DragDropRuleRow::SourceLabel() const
    {
        switch (_rule.Source)
        {
        case Control::DragDropRuleSource::Path:
            return RS_(L"DragDropRules_SourcePath/Content");
        case Control::DragDropRuleSource::Text:
            return RS_(L"DragDropRules_SourceText/Content");
        default:
            return RS_(L"DragDropRules_SourceAny/Content");
        }
    }

    hstring DragDropRuleRow::Pattern() const
    {
        return _rule.Pattern;
    }

    hstring DragDropRuleRow::Replacement() const
    {
        return _rule.Replacement;
    }

    hstring DragDropRuleRow::OutputLabel() const
    {
        switch (_rule.Output)
        {
        case Control::DragDropRuleOutput::Path:
            return RS_(L"DragDropRules_OutputPath/Content");
        case Control::DragDropRuleOutput::Text:
            return RS_(L"DragDropRules_OutputText/Content");
        default:
            return RS_(L"DragDropRules_OutputInherit/Content");
        }
    }

    DragDropRulesEditor::DragDropRulesEditor()
    {
        InitializeComponent();
        ApplyButton().Content(box_value(RS_(L"DragDropRules_Dialog/PrimaryButtonText")));
        CancelButton().Content(box_value(RS_(L"DragDropRules_Dialog/CloseButtonText")));
    }

    DragDropRulesEditor::RuleList DragDropRulesEditor::Rules() const
    {
        return _rules;
    }

    void DragDropRulesEditor::Rules(const RuleList& rules)
    {
        if (_rules == rules)
        {
            return;
        }

        // A profile reset or settings reload invalidates the row being edited.
        if (RuleForm().Visibility() == Visibility::Visible)
        {
            _closeForm();
        }
        _rules = rules;
        std::vector<IInspectable> rows;
        if (_rules)
        {
            rows.reserve(_rules.Size());
            for (const auto& rule : _rules)
            {
                rows.push_back(winrt::make<DragDropRuleRow>(rule));
            }
        }

        const auto empty = rows.empty();
        RulesListPanel().Visibility(empty ? Visibility::Collapsed : Visibility::Visible);
        EmptyRules().Visibility(empty ? Visibility::Visible : Visibility::Collapsed);
        RulesList().ItemsSource(winrt::single_threaded_observable_vector(std::move(rows)));
        _updateButtons();
    }

    winrt::event_token DragDropRulesEditor::RulesChanged(const RulesChangedHandler& handler)
    {
        return _rulesChanged.add(handler);
    }

    void DragDropRulesEditor::RulesChanged(const winrt::event_token& token) noexcept
    {
        _rulesChanged.remove(token);
    }

    std::vector<Control::DragDropRule> DragDropRulesEditor::_copyRules() const
    {
        std::vector<Control::DragDropRule> result;
        if (_rules)
        {
            result.reserve(_rules.Size());
            for (const auto& rule : _rules)
            {
                result.push_back(rule);
            }
        }
        return result;
    }

    void DragDropRulesEditor::_updateButtons()
    {
        const auto index = RulesList().SelectedIndex();
        const auto count = _rules ? _rules.Size() : 0;
        const auto selected = index >= 0 && static_cast<uint32_t>(index) < count;
        EditButton().IsEnabled(selected);
        DeleteButton().IsEnabled(selected);
        MoveUpButton().IsEnabled(selected && index > 0);
        MoveDownButton().IsEnabled(selected && static_cast<uint32_t>(index) + 1 < count);
    }

    void DragDropRulesEditor::RulesList_SelectionChanged(const IInspectable&, const SelectionChangedEventArgs&)
    {
        _updateButtons();
    }

    void DragDropRulesEditor::_commitRules(std::vector<Control::DragDropRule> rules, const int32_t selectedIndex)
    {
        Rules(winrt::single_threaded_vector(std::move(rules)).GetView());
        RulesList().SelectedIndex(selectedIndex);
        _rulesChanged(*this, nullptr);
    }

    void DragDropRulesEditor::Add_Click(const IInspectable&, const RoutedEventArgs&)
    {
        _editRule(-1);
    }

    void DragDropRulesEditor::Edit_Click(const IInspectable&, const RoutedEventArgs&)
    {
        if (const auto index = RulesList().SelectedIndex(); index >= 0)
        {
            _editRule(index);
        }
    }

    void DragDropRulesEditor::Delete_Click(const IInspectable&, const RoutedEventArgs&)
    {
        if (const auto index = RulesList().SelectedIndex(); index >= 0)
        {
            auto rules = _copyRules();
            rules.erase(rules.begin() + index);
            const auto selected = std::min(index, gsl::narrow_cast<int32_t>(rules.size()) - 1);
            _commitRules(std::move(rules), selected);
        }
    }

    void DragDropRulesEditor::MoveUp_Click(const IInspectable&, const RoutedEventArgs&)
    {
        _moveRule(-1);
    }

    void DragDropRulesEditor::MoveDown_Click(const IInspectable&, const RoutedEventArgs&)
    {
        _moveRule(1);
    }

    void DragDropRulesEditor::_moveRule(const int32_t offset)
    {
        const auto index = RulesList().SelectedIndex();
        const auto destination = index + offset;
        if (_rules && index >= 0 && destination >= 0 && static_cast<uint32_t>(destination) < _rules.Size())
        {
            auto rules = _copyRules();
            std::swap(rules.at(index), rules.at(destination));
            _commitRules(std::move(rules), destination);
        }
    }

    void DragDropRulesEditor::_editRule(const int32_t index)
    {
        _editIndex = index;
        const auto rule = index < 0 ? Control::DragDropRule{} : _rules.GetAt(static_cast<uint32_t>(index));
        SourceBox().SelectedIndex(static_cast<int32_t>(rule.Source));
        PatternBox().Text(rule.Pattern);
        ReplacementBox().Text(rule.Replacement);
        OutputBox().SelectedIndex(static_cast<int32_t>(rule.Output));
        PatternError().Visibility(Visibility::Collapsed);
        ReplacementError().Visibility(Visibility::Collapsed);

        // The text boxes can normalize line endings. Keep the original strings
        // when the corresponding field was left alone.
        _originalPatternText = PatternBox().Text();
        _originalReplacementText = ReplacementBox().Text();
        RuleCommands().IsEnabled(false);
        RulesList().IsEnabled(false);
        RuleForm().Visibility(Visibility::Visible);
        PatternBox().Focus(FocusState::Programmatic);
    }

    void DragDropRulesEditor::_closeForm()
    {
        RuleForm().Visibility(Visibility::Collapsed);
        RuleCommands().IsEnabled(true);
        RulesList().IsEnabled(true);
    }

    void DragDropRulesEditor::Cancel_Click(const IInspectable&, const RoutedEventArgs&)
    {
        _closeForm();
        (_editIndex < 0 ? AddButton() : EditButton()).Focus(FocusState::Programmatic);
    }

    void DragDropRulesEditor::Apply_Click(const IInspectable&, const RoutedEventArgs&)
    {
        if (!_validateRule())
        {
            return;
        }

        auto rules = _copyRules();
        if (_editIndex < 0)
        {
            _editIndex = gsl::narrow_cast<int32_t>(rules.size());
            rules.emplace_back();
        }
        auto& rule = rules.at(_editIndex);
        rule.Source = static_cast<Control::DragDropRuleSource>(SourceBox().SelectedIndex());
        rule.Output = static_cast<Control::DragDropRuleOutput>(OutputBox().SelectedIndex());
        if (const auto pattern = PatternBox().Text(); pattern != _originalPatternText)
        {
            rule.Pattern = pattern;
        }
        if (const auto replacement = ReplacementBox().Text(); replacement != _originalReplacementText)
        {
            rule.Replacement = replacement;
        }

        _closeForm();
        _commitRules(std::move(rules), _editIndex);
        EditButton().Focus(FocusState::Programmatic);
    }

    void DragDropRulesEditor::InsertTemplate_Click(const IInspectable& sender, const RoutedEventArgs&)
    {
        const auto token = sender.as<MenuFlyoutItem>().Text();
        auto box = ReplacementBox();
        const auto start = box.SelectionStart();
        std::wstring replacement{ box.Text() };
        replacement.replace(start, box.SelectionLength(), token);
        box.Text(hstring{ replacement });
        box.Focus(FocusState::Programmatic);
        box.Select(start + gsl::narrow_cast<int32_t>(token.size()), 0);
    }

    bool DragDropRulesEditor::_validateRule()
    {
        UErrorCode status = U_ZERO_ERROR;
        const auto pattern = til::ICU::CreateRegex(PatternBox().Text(), 0, &status);
        const auto validPattern = pattern && U_SUCCESS(status);
        SYSTEMTIME now{};
        GetLocalTime(&now);
        const auto validReplacement = ::Microsoft::Terminal::Control::ExpandDragDropReplacement(ReplacementBox().Text(), now).has_value();

        PatternError().Visibility(validPattern ? Visibility::Collapsed : Visibility::Visible);
        ReplacementError().Visibility(validReplacement ? Visibility::Collapsed : Visibility::Visible);
        if (!validPattern || !validReplacement)
        {
            const auto invalidField = validPattern ? ReplacementBox() : PatternBox();
            invalidField.Focus(FocusState::Programmatic);
            return false;
        }
        return true;
    }
}
