#pragma once

#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace xclone::dsa {

/**
 * @brief Unit I: Static 2D Array (7 days x 24 hours) for weekly engagement analytics.
 *
 * Demonstrates static compile-time contiguous row-major 2D array allocation
 * (int counts[7][24]) vs dynamic heap allocation in DynamicArray.
 */
class EngagementMatrix {
public:
    static constexpr size_t kDays = 7;    // 0 = Sunday .. 6 = Saturday
    static constexpr size_t kHours = 24;  // 0 .. 23

    EngagementMatrix() { reset(); }

    void reset() noexcept {
        for (size_t d = 0; d < kDays; ++d) {
            for (size_t h = 0; h < kHours; ++h) {
                counts_[d][h] = 0;
            }
        }
    }

    /// Records an engagement event at (day_of_week, hour_of_day). O(1).
    void record(size_t day_of_week, size_t hour_of_day, uint64_t delta = 1) {
        validate(day_of_week, hour_of_day);
        counts_[day_of_week][hour_of_day] += delta;
    }

    uint64_t get(size_t day_of_week, size_t hour_of_day) const {
        validate(day_of_week, hour_of_day);
        return counts_[day_of_week][hour_of_day];
    }

    uint64_t total_for_day(size_t day_of_week) const {
        if (day_of_week >= kDays) {
            throw std::out_of_range("EngagementMatrix day out of bounds");
        }
        uint64_t sum = 0;
        for (size_t h = 0; h < kHours; ++h) {
            sum += counts_[day_of_week][h];
        }
        return sum;
    }

    uint64_t total_all() const noexcept {
        uint64_t sum = 0;
        for (size_t d = 0; d < kDays; ++d) {
            for (size_t h = 0; h < kHours; ++h) {
                sum += counts_[d][h];
            }
        }
        return sum;
    }

private:
    uint64_t counts_[kDays][kHours]{};

    static void validate(size_t day, size_t hour) {
        if (day >= kDays || hour >= kHours) {
            throw std::out_of_range("EngagementMatrix (day, hour) out of bounds");
        }
    }
};

}  // namespace xclone::dsa
