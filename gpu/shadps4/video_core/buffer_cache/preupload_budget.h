// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>

namespace VideoCore {
// Upload tracking works in whole pages, including the prefix of an unaligned request.
// Select an end whose actual page coverage fits the remaining transfer budget.
inline std::uint64_t PreuploadWindowEnd(std::uint64_t start, std::uint64_t end,
                                      std::uint64_t remaining, std::uint64_t page_size) {
    if (start >= end || remaining < page_size) {
        return start;
    }
    const auto page_start = start - start % page_size;
    const auto available = remaining - remaining % page_size;
    const auto limit = page_start + std::min(end - page_start, available);
    return std::max(start, limit - limit % page_size);
}
} // namespace VideoCore
