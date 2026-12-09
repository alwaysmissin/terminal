// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <winrt/Microsoft.Terminal.Control.h>

namespace winrt::Microsoft::Terminal::Control::implementation
{
    std::optional<std::wstring> FormatDroppedText(std::wstring_view text, const IControlSettings& settings, const SYSTEMTIME& dropTime);
    std::optional<std::wstring> FormatDroppedPaths(std::vector<std::wstring> paths, const IControlSettings& settings, const SYSTEMTIME& dropTime);
}
