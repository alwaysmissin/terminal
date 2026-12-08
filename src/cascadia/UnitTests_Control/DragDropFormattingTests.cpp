// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#include "pch.h"
#include "../TerminalControl/DragDropFormatting.h"
#include "MockControlSettings.h"

using namespace WEX::TestExecution;
using namespace winrt::Microsoft::Terminal::Control;
using namespace winrt::Microsoft::Terminal::Control::implementation;

namespace ControlUnitTests
{
    class DragDropFormattingTests
    {
        TEST_CLASS(DragDropFormattingTests);

        TEST_METHOD(FormatWslPaths);
        TEST_METHOD(FormatImTextAsPath);
        TEST_METHOD(ReplaceAllMatchesWithFirstRule);
        TEST_METHOD(OmitEmptyResults);
        TEST_METHOD(FormatUnmatchedItems);
    };

    void DragDropFormattingTests::FormatWslPaths()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->PathTranslationStyle(PathTranslationStyle::WSL);
        settings->DragDropDelimiter(L" | ");
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { L"^/mnt/r(/|$)", L"/home/chenjd01$1", DragDropRuleSource::Path, DragDropRuleOutput::SameAsInput },
            { L"^/mnt/r/", L"/fallback/", DragDropRuleSource::Any, DragDropRuleOutput::SameAsInput },
        }).GetView());

        std::vector<std::wstring> paths{
            LR"(R:\program\O'Brien 测试.txt)",
            LR"(\\wsl.localhost\Ubuntu\mnt\r)",
            LR"(R:\)",
            LR"(\\wsl$\Ubuntu\mnt\repo\keep.txt)",
        };
        const auto result = FormatDroppedPaths(std::move(paths), *settings);
        VERIFY_ARE_EQUAL(L"'/home/chenjd01/program/O'\\''Brien 测试.txt' | '/home/chenjd01' | '/home/chenjd01/' | '/mnt/repo/keep.txt'", result.value());
    }

    void DragDropFormattingTests::FormatImTextAsPath()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->PathTranslationStyle(PathTranslationStyle::WSL);
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { L".+", L"wrong source", DragDropRuleSource::Path, DragDropRuleOutput::SameAsInput },
            { L"[", L"invalid pattern", DragDropRuleSource::Text, DragDropRuleOutput::SameAsInput },
            { L".+", L"$9", DragDropRuleSource::Text, DragDropRuleOutput::SameAsInput },
            { LR"(^\[文件: (.+)\]$)", L"/mnt/d/Download/$1", DragDropRuleSource::Text, DragDropRuleOutput::Path },
        }).GetView());

        VERIFY_ARE_EQUAL(L"'/mnt/d/Download/测试 O'\\''Brien.txt'", FormatDroppedText(L"[文件: 测试 O'Brien.txt]", *settings).value());
        VERIFY_ARE_EQUAL(L"plain text with spaces", FormatDroppedText(L"plain text with spaces", *settings).value());
    }

    void DragDropFormattingTests::ReplaceAllMatchesWithFirstRule()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { LR"(^C:\\)", L"file: ", DragDropRuleSource::Path, DragDropRuleOutput::Text },
            { L"(cat)", L"<$1>", DragDropRuleSource::Any, DragDropRuleOutput::SameAsInput },
            { L".+", L"fallback", DragDropRuleSource::Text, DragDropRuleOutput::SameAsInput },
        }).GetView());

        VERIFY_ARE_EQUAL(L"<cat> <cat>", FormatDroppedText(L"cat cat", *settings).value());
        VERIFY_ARE_EQUAL(L"fallback", FormatDroppedText(L"dog", *settings).value());
        VERIFY_ARE_EQUAL(LR"(file: My Files\cat.txt)", FormatDroppedPaths({ LR"(C:\My Files\cat.txt)" }, *settings).value());
    }

    void DragDropFormattingTests::OmitEmptyResults()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->DragDropDelimiter(L"; ");
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { LR"(^C:\\omit\.txt$)", L"", DragDropRuleSource::Path, DragDropRuleOutput::SameAsInput },
            { L"^omit$", L"", DragDropRuleSource::Text, DragDropRuleOutput::SameAsInput },
        }).GetView());

        const auto result = FormatDroppedPaths({ LR"(C:\omit.txt)", LR"(C:\one.txt)", LR"(C:\omit.txt)", LR"(C:\two.txt)", LR"(C:\omit.txt)" }, *settings);
        VERIFY_ARE_EQUAL(L"C:\\one.txt; C:\\two.txt", result.value());
        VERIFY_IS_FALSE(FormatDroppedPaths({ LR"(C:\omit.txt)" }, *settings).has_value());
        VERIFY_IS_FALSE(FormatDroppedText(L"omit", *settings).has_value());
    }

    void DragDropFormattingTests::FormatUnmatchedItems()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        VERIFY_ARE_EQUAL(LR"("C:\My Files\hello.txt")", FormatDroppedPaths({ LR"(C:\My Files\hello.txt)" }, *settings).value());
        VERIFY_ARE_EQUAL(L"plain text with spaces", FormatDroppedText(L"plain text with spaces", *settings).value());
    }
}
