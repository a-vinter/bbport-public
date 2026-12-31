// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <limits>
#include "video_core/buffer_cache/preupload_budget.h"

int main() {
    using VideoCore::PreuploadWindowEnd;
    constexpr std::uint64_t page = 4096, mib = 1 << 20;
    assert(PreuploadWindowEnd(0, 4 * mib, 0, page) == 0);
    assert(PreuploadWindowEnd(0, 4 * mib, 3 * mib, page) == 3 * mib);
    assert(PreuploadWindowEnd(3 * mib, 4 * mib, mib, page) == 4 * mib);
    assert(PreuploadWindowEnd(0, page, page - 1, page) == 0);
    assert(PreuploadWindowEnd(123, 2 * page, page, page) == page);
    assert(PreuploadWindowEnd(2 * page, 2 * page + 123, mib, page) == 2 * page);
    assert(PreuploadWindowEnd(100, 99, mib, page) == 100);
    // Coverage includes the first partial page. It must still fit the byte budget.
    for (std::uint64_t start = 0; start < 3 * page; start += 127) {
        for (std::uint64_t budget = 0; budget < 6 * page; budget += 313) {
            const auto end = PreuploadWindowEnd(start, 8 * page, budget, page);
            assert(end >= start && end <= 8 * page);
            if (end > start) {
                assert(end % page == 0);
                assert(end - (start - start % page) <= budget);
            }
        }
    }
    // Repeated small budgets resume within a 4 MiB region instead of dropping its remainder.
    std::uint64_t at = 0;
    unsigned calls = 0;
    while (at < 8 * mib) {
        const auto region_end = std::min<std::uint64_t>(8 * mib, (at / (4 * mib) + 1) * 4 * mib);
        const auto next = PreuploadWindowEnd(at, region_end, mib, page);
        assert(next > at && next - at <= mib);
        at = next;
        ++calls;
    }
    assert(calls == 8);
    const auto max = std::numeric_limits<std::uint64_t>::max();
    assert(PreuploadWindowEnd(max - 2 * page, max, max, page) == max - max % page);
    std::puts("pre-upload zero/small/partial-page/resume/overflow budget checks passed");
}
