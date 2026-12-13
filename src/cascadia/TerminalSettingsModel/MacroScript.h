// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include <chrono>
#include <optional>
#include <string_view>
#include <vector>

namespace Microsoft::Terminal::Settings::Model::Macros
{
    inline constexpr std::wstring_view MenuName{ L"宏 / Macro" };
    inline constexpr std::wstring_view NewName{ L"新建宏" };
    inline constexpr std::wstring_view ManageName{ L"管理宏" };

    inline bool IsValidName(const std::wstring_view name) noexcept
    {
        return name.find_first_not_of(L" \t\r\n") != name.npos &&
               name.find_first_of(L"\r\n") == name.npos && name != NewName && name != ManageName;
    }

    struct Step
    {
        std::wstring_view Text;
        std::chrono::milliseconds Delay{};
    };

    struct Script
    {
        std::vector<Step> Steps;
        size_t ErrorLine{};
    };

    // Decimal seconds, independent of the user's locale. Keep the result within
    // the range of a finite Win32 timer and reject sub-millisecond precision.
    inline std::optional<std::chrono::milliseconds> ParseDelay(std::wstring_view value) noexcept
    {
        const auto dot = value.find(L'.');
        const auto whole = value.substr(0, dot);
        if (whole.empty())
        {
            return {};
        }
        int64_t seconds = 0;
        for (const auto ch : whole)
        {
            if (ch < L'0' || ch > L'9')
            {
                return {};
            }
            seconds = seconds * 10 + (ch - L'0');
            if (seconds > 4294967)
            {
                return {};
            }
        }
        auto ms = seconds * 1000;
        if (dot != value.npos)
        {
            const auto fraction = value.substr(dot + 1);
            if (fraction.empty() || fraction.size() > 3)
            {
                return {};
            }
            int scale = 100;
            for (const auto ch : fraction)
            {
                if (ch < L'0' || ch > L'9')
                {
                    return {};
                }
                ms += (ch - L'0') * scale;
                scale /= 10;
            }
        }
        if (ms >= UINT32_MAX)
        {
            return {};
        }
        return std::chrono::milliseconds{ ms };
    }

    // The caller owns the source string for the lifetime of the returned views.
    inline Script Parse(std::wstring_view source)
    {
        Script result;
        for (size_t number = 1; !source.empty(); ++number)
        {
            const auto end = source.find_first_of(L"\r\n");
            auto line = source.substr(0, end);
            source.remove_prefix(line.size());
            if (!source.empty())
            {
                source.remove_prefix(source.starts_with(L"\r\n") ? 2 : 1);
            }
            if (line.empty())
            {
                continue;
            }
            if (line == L"$return")
            {
                line = L"\r";
            }
            else if (line.starts_with(L"$$"))
            {
                line.remove_prefix(1);
            }
            else if (line.starts_with(L'$'))
            {
                constexpr std::wstring_view sleep{ L"$sleep " };
                if (line.starts_with(sleep))
                {
                    if (const auto delay = ParseDelay(line.substr(sleep.size())))
                    {
                        result.Steps.push_back({ {}, *delay });
                        continue;
                    }
                }
                return { {}, number };
            }
            result.Steps.push_back({ line, {} });
        }
        return result;
    }
}
