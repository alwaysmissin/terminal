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
    static constexpr SYSTEMTIME december{ 2026, 12, 2, 1, 0, 1, 2, 0 };

    class DragDropFormattingTests
    {
        TEST_CLASS(DragDropFormattingTests);

        TEST_METHOD(FormatWslPaths);
        TEST_METHOD(FormatImTextAsPath);
        TEST_METHOD(ReplaceAllMatchesWithFirstRule);
        TEST_METHOD(OmitEmptyResults);
        TEST_METHOD(FormatUnmatchedItems);
        TEST_METHOD(FormatDateAndTimeVariables);
        TEST_METHOD(CombineVariablesWithCaptures);
        TEST_METHOD(SkipInvalidVariables);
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
        const auto result = FormatDroppedPaths(std::move(paths), *settings, december);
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

        VERIFY_ARE_EQUAL(L"'/mnt/d/Download/测试 O'\\''Brien.txt'", FormatDroppedText(L"[文件: 测试 O'Brien.txt]", *settings, december).value());
        VERIFY_ARE_EQUAL(L"plain text with spaces", FormatDroppedText(L"plain text with spaces", *settings, december).value());
    }

    void DragDropFormattingTests::ReplaceAllMatchesWithFirstRule()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { LR"(^C:\\)", L"file: ", DragDropRuleSource::Path, DragDropRuleOutput::Text },
            { L"(cat)", L"<$1>", DragDropRuleSource::Any, DragDropRuleOutput::SameAsInput },
            { L".+", L"fallback", DragDropRuleSource::Text, DragDropRuleOutput::SameAsInput },
        }).GetView());

        VERIFY_ARE_EQUAL(L"<cat> <cat>", FormatDroppedText(L"cat cat", *settings, december).value());
        VERIFY_ARE_EQUAL(L"fallback", FormatDroppedText(L"dog", *settings, december).value());
        VERIFY_ARE_EQUAL(LR"(file: My Files\cat.txt)", FormatDroppedPaths({ LR"(C:\My Files\cat.txt)" }, *settings, december).value());
    }

    void DragDropFormattingTests::OmitEmptyResults()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->DragDropDelimiter(L"; ");
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { LR"(^C:\\omit\.txt$)", L"", DragDropRuleSource::Path, DragDropRuleOutput::SameAsInput },
            { L"^omit$", L"", DragDropRuleSource::Text, DragDropRuleOutput::SameAsInput },
        }).GetView());

        const auto result = FormatDroppedPaths({ LR"(C:\omit.txt)", LR"(C:\one.txt)", LR"(C:\omit.txt)", LR"(C:\two.txt)", LR"(C:\omit.txt)" }, *settings, december);
        VERIFY_ARE_EQUAL(L"C:\\one.txt; C:\\two.txt", result.value());
        VERIFY_IS_FALSE(FormatDroppedPaths({ LR"(C:\omit.txt)" }, *settings, december).has_value());
        VERIFY_IS_FALSE(FormatDroppedText(L"omit", *settings, december).has_value());
    }

    void DragDropFormattingTests::FormatUnmatchedItems()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        VERIFY_ARE_EQUAL(LR"("C:\My Files\hello.txt")", FormatDroppedPaths({ LR"(C:\My Files\hello.txt)" }, *settings, december).value());
        VERIFY_ARE_EQUAL(L"plain text with spaces", FormatDroppedText(L"plain text with spaces", *settings, december).value());
    }

    void DragDropFormattingTests::FormatDateAndTimeVariables()
    {
        static constexpr SYSTEMTIME november{ 2026, 11, 1, 30, 23, 59, 58, 0 };
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->PathTranslationStyle(PathTranslationStyle::WSL);
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { LR"(^\[文件：(.+)\]$)", L"/cache/${date:yyyy-MM}/${time:HH-mm-ss}/$1", DragDropRuleSource::Text, DragDropRuleOutput::Path },
            { L"^/mnt/r/(.+)$", L"/cache/${date:yyyyMMdd_HHmmss}/$1", DragDropRuleSource::Path, DragDropRuleOutput::Path },
        }).GetView());

        constexpr auto attachment = L"[文件：测试 O'Brien.txt]";
        VERIFY_ARE_EQUAL(L"'/cache/2026-11/23-59-58/测试 O'\\''Brien.txt'", FormatDroppedText(attachment, *settings, november).value());
        VERIFY_ARE_EQUAL(L"'/cache/2026-12/00-01-02/测试 O'\\''Brien.txt'", FormatDroppedText(attachment, *settings, december).value());
        VERIFY_ARE_EQUAL(L"'/cache/2026-12/00-01-02/${date:yyyy}.txt'", FormatDroppedText(L"[文件：${date:yyyy}.txt]", *settings, december).value());

        const auto batch = FormatDroppedPaths({ LR"(R:\one.txt)", LR"(R:\two.txt)" }, *settings, december);
        VERIFY_ARE_EQUAL(L"'/cache/20261201_000102/one.txt' '/cache/20261201_000102/two.txt'", batch.value());
    }

    void DragDropFormattingTests::CombineVariablesWithCaptures()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { L"(?<date>a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)(l)", LR"($1${date:yyyy}/${date}/\${time:HH}/${time:'$9'HH})", DragDropRuleSource::Text, DragDropRuleOutput::Text },
        }).GetView());

        VERIFY_ARE_EQUAL(L"a2026/a/${time:HH}/$900", FormatDroppedText(L"abcdefghijkl", *settings, december).value());
    }

    void DragDropFormattingTests::SkipInvalidVariables()
    {
        const auto settings = winrt::make_self<MockControlSettings>();
        settings->DragDropRules(winrt::single_threaded_vector<DragDropRule>({
            { L".+", L"${clock:yyyy}", DragDropRuleSource::Any, DragDropRuleOutput::Text },
            { L".+", L"${date:}", DragDropRuleSource::Any, DragDropRuleOutput::Text },
            { L".+", L"${date:YYYY}", DragDropRuleSource::Any, DragDropRuleOutput::Text },
            { L".+", L"${date:yyyy", DragDropRuleSource::Any, DragDropRuleOutput::Text },
            { L".+", L"${time:HH-'UTC}", DragDropRuleSource::Any, DragDropRuleOutput::Text },
            { L".+", L"fallback", DragDropRuleSource::Any, DragDropRuleOutput::Text },
        }).GetView());

        VERIFY_ARE_EQUAL(L"fallback", FormatDroppedText(L"drop", *settings, december).value());
    }
}
