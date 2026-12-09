// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <windows.h>

namespace Microsoft::Terminal::Control
{
    namespace details
    {
        inline std::optional<std::wstring> FormatDropTime(std::wstring_view format, const SYSTEMTIME& time)
        {
            if (format.empty())
            {
                return std::nullopt;
            }

            struct Field
            {
                std::wstring_view token;
                WORD SYSTEMTIME::* value;
            };
            static constexpr Field fields[]{
                { L"yyyy", &SYSTEMTIME::wYear },
                { L"MM", &SYSTEMTIME::wMonth },
                { L"dd", &SYSTEMTIME::wDay },
                { L"HH", &SYSTEMTIME::wHour },
                { L"mm", &SYSTEMTIME::wMinute },
                { L"ss", &SYSTEMTIME::wSecond },
            };

            std::wstring result;
            bool quoted = false;
            while (!format.empty())
            {
                const auto ch = format.front();
                if (ch == L'\'')
                {
                    format.remove_prefix(1);
                    if (format.starts_with(L'\''))
                    {
                        result.push_back(ch);
                        format.remove_prefix(1);
                    }
                    else
                    {
                        quoted = !quoted;
                    }
                }
                else if (!quoted && ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z')))
                {
                    const auto token = format.substr(0, format.find_first_not_of(ch));
                    const auto field = std::ranges::find(fields, token, &Field::token);
                    if (field == std::end(fields))
                    {
                        return std::nullopt;
                    }
                    const auto digits = std::to_wstring(time.*field->value);
                    if (digits.size() < token.size())
                    {
                        result.append(token.size() - digits.size(), L'0');
                    }
                    result += digits;
                    format.remove_prefix(token.size());
                }
                else
                {
                    result.push_back(ch);
                    format.remove_prefix(1);
                }
            }
            if (quoted)
            {
                return std::nullopt;
            }
            return result;
        }

        inline void AppendReplacementLiteral(std::wstring& replacement, std::wstring_view value)
        {
            // Quote every code point so that a digit following $1 cannot extend
            // the capture reference.
            for (size_t index = 0; index < value.size(); ++index)
            {
                const auto ch = value[index];
                replacement.push_back(L'\\');
                replacement.push_back(ch);
                if (IS_HIGH_SURROGATE(ch) && index + 1 < value.size() && IS_LOW_SURROGATE(value[index + 1]))
                {
                    replacement.push_back(value[++index]);
                }
            }
        }
    }

    // Expand only template variables, before ICU substitutes any captured text.
    inline std::optional<std::wstring> ExpandDragDropReplacement(std::wstring_view replacement, const SYSTEMTIME& time)
    {
        std::wstring expanded;
        expanded.reserve(replacement.size());
        while (!replacement.empty())
        {
            if (replacement.starts_with(L'\\') && replacement.size() > 1)
            {
                expanded.append(replacement.substr(0, 2));
                replacement.remove_prefix(2);
            }
            else if (replacement.starts_with(L"${"))
            {
                const auto end = replacement.find(L'}', 2);
                if (end == std::wstring_view::npos)
                {
                    return std::nullopt;
                }

                const auto expression = replacement.substr(2, end - 2);
                const auto separator = expression.find(L':');
                if (separator == std::wstring_view::npos)
                {
                    // ICU will resolve the existing named capture reference.
                    expanded.append(replacement.substr(0, end + 1));
                }
                else
                {
                    const auto variable = expression.substr(0, separator);
                    if (variable != L"date" && variable != L"time")
                    {
                        return std::nullopt;
                    }
                    const auto value = details::FormatDropTime(expression.substr(separator + 1), time);
                    if (!value)
                    {
                        return std::nullopt;
                    }
                    details::AppendReplacementLiteral(expanded, *value);
                }
                replacement.remove_prefix(end + 1);
            }
            else
            {
                expanded.push_back(replacement.front());
                replacement.remove_prefix(1);
            }
        }
        return expanded;
    }
}
