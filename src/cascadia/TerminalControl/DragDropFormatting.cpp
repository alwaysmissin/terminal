// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#include "pch.h"
#include "DragDropFormatting.h"

#include <DragDropReplacement.h>
#include <til/regex.h>

namespace winrt::Microsoft::Terminal::Control::implementation
{
    struct CompiledDragDropRule
    {
        til::ICU::unique_uregex pattern;
        std::wstring replacement;
        DragDropRuleOutput output;
        uint32_t index;
    };

    static std::vector<CompiledDragDropRule> _compileRules(const IControlSettings& settings, const DragDropRuleSource source, const SYSTEMTIME& dropTime)
    {
        std::vector<CompiledDragDropRule> compiled;
        if (const auto rules = settings.DragDropRules())
        {
            const auto count = rules.Size();
            for (uint32_t index = 0; index < count; ++index)
            {
                const auto rule = rules.GetAt(index);
                if (rule.Source != DragDropRuleSource::Any && rule.Source != source)
                {
                    continue;
                }

                UErrorCode status = U_ZERO_ERROR;
                auto pattern = til::ICU::CreateRegex(rule.Pattern, 0, &status);
                if (U_FAILURE(status))
                {
                    LOG_HR_MSG(E_INVALIDARG, "Drag and drop rule %u has an invalid pattern (ICU error %d)", index, static_cast<int>(status));
                    continue;
                }

                auto replacement = ::Microsoft::Terminal::Control::ExpandDragDropReplacement(rule.Replacement, dropTime);
                if (!replacement)
                {
                    LOG_HR_MSG(E_INVALIDARG, "Drag and drop rule %u has an invalid replacement template", index);
                    continue;
                }

                compiled.push_back({ std::move(pattern), std::move(*replacement), rule.Output, index });
            }
        }
        return compiled;
    }

    static std::optional<std::wstring> _replaceMatches(const CompiledDragDropRule& rule, const std::wstring& input)
    {
        const auto regex = rule.pattern.get();
        UErrorCode status = U_ZERO_ERROR;
        const auto inputLength = gsl::narrow<int32_t>(input.size());
        uregex_setText(regex, reinterpret_cast<const char16_t*>(input.data()), inputLength, &status);
        // ICU borrows the subject. Detach it before the caller modifies or destroys it.
        const auto detachText = wil::scope_exit([&]() noexcept {
            UErrorCode resetStatus = U_ZERO_ERROR;
            uregex_setText(regex, u"", 0, &resetStatus);
        });

        std::optional<std::wstring> result;
        if (uregex_find(regex, 0, &status))
        {
            const auto replacement = reinterpret_cast<const char16_t*>(rule.replacement.c_str());
            const auto replacementLength = gsl::narrow<int32_t>(rule.replacement.size());
            result.emplace(input.size(), L'\0');
            auto length = uregex_replaceAll(regex, replacement, replacementLength, reinterpret_cast<char16_t*>(result->data()), inputLength, &status);
            if (status == U_BUFFER_OVERFLOW_ERROR)
            {
                status = U_ZERO_ERROR;
                result->resize(gsl::narrow_cast<size_t>(length));
                length = uregex_replaceAll(regex, replacement, replacementLength, reinterpret_cast<char16_t*>(result->data()), length, &status);
            }
            if (U_SUCCESS(status))
            {
                result->resize(gsl::narrow_cast<size_t>(length));
            }
        }

        if (U_FAILURE(status))
        {
            LOG_HR_MSG(E_INVALIDARG, "Drag and drop rule %u could not replace matches (ICU error %d)", rule.index, static_cast<int>(status));
            return std::nullopt;
        }
        return result;
    }

    static void _translatePathInPlace(std::wstring& fullPath, const PathTranslationStyle translationStyle)
    {
        static constexpr wil::zwstring_view s_pathPrefixes[] = {
            {},
            /* WSL */ L"/mnt/",
            /* Cygwin */ L"/cygdrive/",
            /* MSYS2 */ L"/",
            /* MinGW */ {},
        };

        if (translationStyle == PathTranslationStyle::None)
        {
            return;
        }

        // All of the other path translation modes result in /-delimited paths.
        std::replace(fullPath.begin(), fullPath.end(), L'\\', L'/');

        if (translationStyle == PathTranslationStyle::MinGW)
        {
            return;
        }

        if (fullPath.size() >= 2 && fullPath.at(1) == L':')
        {
            // C:/foo/bar -> Cc/foo/bar -> [PREFIX]c/foo/bar
            fullPath.at(1) = til::tolower_ascii(fullPath.at(0));
            fullPath.replace(0, 1, s_pathPrefixes[static_cast<int>(translationStyle)]);
        }
        else if (translationStyle == PathTranslationStyle::WSL)
        {
            static constexpr std::wstring_view wslPathPrefixes[] = { L"//wsl.localhost/", L"//wsl$/" };
            for (const auto prefix : wslPathPrefixes)
            {
                if (fullPath.starts_with(prefix))
                {
                    if (const auto idx = fullPath.find(L'/', prefix.size()); idx != std::wstring::npos)
                    {
                        // //wsl.localhost/Ubuntu/foo/bar -> /foo/bar
                        fullPath.erase(0, idx);
                    }
                    else
                    {
                        fullPath = L"/";
                    }
                    break;
                }
            }
        }
    }

    static void _quotePathInPlace(std::wstring& path, const PathTranslationStyle translationStyle)
    {
        const auto posix = translationStyle != PathTranslationStyle::None;
        if (posix)
        {
            // Close the single-quoted string, insert an escaped quote, then reopen the string.
            static constexpr std::wstring_view escapedQuote = L"'\\''";
            size_t pos = 0;
            while ((pos = path.find(L'\'', pos)) != std::wstring::npos)
            {
                path.replace(pos, 1, escapedQuote);
                pos += escapedQuote.size();
            }
        }
        else if (path.find(L' ') == std::wstring::npos)
        {
            return;
        }

        const auto quote = posix ? L'\'' : L'"';
        path.insert(path.begin(), quote);
        path.push_back(quote);
    }

    static std::optional<std::wstring> _formatItem(std::wstring input,
                                                  const std::vector<CompiledDragDropRule>& rules,
                                                  DragDropRuleOutput output,
                                                  const PathTranslationStyle translationStyle)
    {
        for (const auto& rule : rules)
        {
            if (auto replacement = _replaceMatches(rule, input))
            {
                if (replacement->empty())
                {
                    return std::nullopt;
                }
                input = std::move(*replacement);
                if (rule.output != DragDropRuleOutput::SameAsInput)
                {
                    output = rule.output;
                }
                break;
            }
        }

        if (output == DragDropRuleOutput::Path)
        {
            _quotePathInPlace(input, translationStyle);
        }
        return input;
    }

    std::optional<std::wstring> FormatDroppedText(const std::wstring_view text, const IControlSettings& settings, const SYSTEMTIME& dropTime)
    {
        const auto rules = _compileRules(settings, DragDropRuleSource::Text, dropTime);
        return _formatItem(std::wstring{ text }, rules, DragDropRuleOutput::Text, settings.PathTranslationStyle());
    }

    std::optional<std::wstring> FormatDroppedPaths(std::vector<std::wstring> paths, const IControlSettings& settings, const SYSTEMTIME& dropTime)
    {
        const auto rules = _compileRules(settings, DragDropRuleSource::Path, dropTime);
        const auto translationStyle = settings.PathTranslationStyle();
        const auto delimiter = settings.DragDropDelimiter();

        std::optional<std::wstring> allPaths;
        for (auto& path : paths)
        {
            _translatePathInPlace(path, translationStyle);
            if (auto formatted = _formatItem(std::move(path), rules, DragDropRuleOutput::Path, translationStyle))
            {
                if (allPaths && !allPaths->empty())
                {
                    *allPaths += delimiter;
                    *allPaths += *formatted;
                }
                else
                {
                    allPaths = std::move(formatted);
                }
            }
        }
        return allPaths;
    }
}
