// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#include "pch.h"
#include "MacrosPage.h"
#include "MacrosPage.g.cpp"
#include "../TerminalSettingsModel/MacroScript.h"

using namespace winrt::Windows::UI::Xaml;
using namespace winrt::Windows::UI::Xaml::Controls;
namespace macros = ::Microsoft::Terminal::Settings::Model::Macros;

namespace winrt::Microsoft::Terminal::Settings::Editor::implementation
{
    MacrosPage::MacrosPage()
    {
        InitializeComponent();
    }

    void MacrosPage::OnNavigatedTo(const Navigation::NavigationEventArgs& args)
    {
        const auto navigation = args.Parameter().as<Editor::NavigateToPageArgs>();
        _settings = navigation.ViewModel().as<Model::GlobalAppSettings>();
        if (const auto list = _settings.Macros())
        {
            _definitions = wil::to_vector(list);
        }
        _refresh();
        if (navigation.ElementToFocus() == L"NameBox")
        {
            _edit(_definitions.size());
            NameBox().Loaded([](const IInspectable& sender, const RoutedEventArgs&) {
                sender.as<TextBox>().Focus(FocusState::Programmatic);
            });
        }
    }

    void MacrosPage::_refresh()
    {
        const auto items = MacroList().Items();
        items.Clear();
        for (const auto& definition : _definitions)
        {
            items.Append(box_value(definition.Name));
        }
        EmptyList().Visibility(_definitions.empty() ? Visibility::Visible : Visibility::Collapsed);
    }

    void MacrosPage::_commit()
    {
        // Replace the view on the settings clone. Never mutate the live settings.
        auto copy = _definitions;
        _settings.Macros(single_threaded_vector(std::move(copy)).GetView());
        _refresh();
    }

    void MacrosPage::_edit(size_t index)
    {
        _index = index;
        const auto definition = index < _definitions.size() ? _definitions[index] : Model::MacroDefinition{};
        NameBox().Text(definition.Name);
        ScriptBox().Text(definition.Script);
        ValidationError().Visibility(Visibility::Collapsed);
        AddButton().IsEnabled(false);
        MacroList().IsEnabled(false);
        EditorForm().Visibility(Visibility::Visible);
        NameBox().Focus(FocusState::Programmatic);
    }

    void MacrosPage::_closeEditor()
    {
        EditorForm().Visibility(Visibility::Collapsed);
        NameBox().Text({});
        ScriptBox().Text({});
        AddButton().IsEnabled(true);
        MacroList().IsEnabled(true);
        AddButton().Focus(FocusState::Programmatic);
    }

    size_t MacrosPage::_indexOfRow(const IInspectable& sender) const
    {
        const auto name = unbox_value<hstring>(sender.as<Button>().DataContext());
        const auto it = std::find_if(_definitions.begin(), _definitions.end(), [&](const auto& item) { return item.Name == name; });
        return static_cast<size_t>(it - _definitions.begin());
    }

    void MacrosPage::Add_Click(const IInspectable&, const RoutedEventArgs&)
    {
        _edit(_definitions.size());
    }

    void MacrosPage::Edit_Click(const IInspectable& sender, const RoutedEventArgs&)
    {
        _edit(_indexOfRow(sender));
    }

    void MacrosPage::Delete_Click(const IInspectable& sender, const RoutedEventArgs&)
    {
        if (const auto index = _indexOfRow(sender); index < _definitions.size())
        {
            _definitions.erase(_definitions.begin() + index);
            _commit();
        }
    }

    bool MacrosPage::ApplyPendingEdit()
    {
        if (EditorForm().Visibility() != Visibility::Visible)
        {
            return true;
        }
        const auto name = NameBox().Text();
        const auto script = ScriptBox().Text();
        const auto error = [&](const TextBox& box, const hstring& message) {
            ValidationError().Text(message);
            ValidationError().Visibility(Visibility::Visible);
            box.Focus(FocusState::Programmatic);
            return false;
        };
        if (!macros::IsValidName(name))
        {
            return error(NameBox(), L"请输入名称。不能使用「新建宏」或「管理宏」作为名称。");
        }
        for (size_t i = 0; i < _definitions.size(); ++i)
        {
            if (i != _index && _definitions[i].Name == name)
            {
                return error(NameBox(), L"此名称已被使用。");
            }
        }
        const auto parsed = macros::Parse(script);
        if (parsed.ErrorLine)
        {
            return error(ScriptBox(), L"第 " + to_hstring(parsed.ErrorLine) + L" 行指令无效。请使用 $return 或 $sleep 加秒数（最多三位小数）。");
        }
        if (parsed.Steps.empty())
        {
            return error(ScriptBox(), L"请输入至少一个步骤。");
        }
        if (_index == _definitions.size())
        {
            _definitions.push_back({ name, script });
        }
        else
        {
            _definitions[_index] = { name, script };
        }
        _commit();
        _closeEditor();
        return true;
    }

    void MacrosPage::Apply_Click(const IInspectable&, const RoutedEventArgs&)
    {
        ApplyPendingEdit();
    }

    void MacrosPage::Cancel_Click(const IInspectable&, const RoutedEventArgs&)
    {
        _closeEditor();
    }

    void MacrosPage::Insert_Click(const IInspectable& sender, const RoutedEventArgs&)
    {
        const auto token = unbox_value<hstring>(sender.as<Button>().Tag());
        const auto box = ScriptBox();
        const auto start = static_cast<size_t>(box.SelectionStart());
        const auto count = static_cast<size_t>(box.SelectionLength());
        std::wstring text{ box.Text() };
        std::wstring insertion;
        if (start && text[start - 1] != L'\r' && text[start - 1] != L'\n')
        {
            insertion += L'\r';
        }
        insertion += token;
        const auto end = start + insertion.size();
        if (start + count == text.size() || (text[start + count] != L'\r' && text[start + count] != L'\n'))
        {
            insertion += L'\r';
        }
        text.replace(start, count, insertion);
        box.Text(hstring{ text });
        box.Focus(FocusState::Programmatic);
        const bool delay = token == L"$sleep 1";
        box.Select(gsl::narrow_cast<int32_t>(delay ? end - 1 : end + 1), delay ? 1 : 0);
    }
}
