#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace lob {
constexpr std::size_t kDepth = 5;
struct Level { double price{0.0}; double qty{0.0}; };
struct BookSnapshot {
    std::int64_t timestamp_ns{0};
    std::uint64_t update_id{0};
    std::array<Level, kDepth> bids{};
    std::array<Level, kDepth> asks{};
};
inline double mid_price(const BookSnapshot& b) {
    return (b.bids[0].price + b.asks[0].price) * 0.5;
}
inline double spread(const BookSnapshot& b) {
    return b.asks[0].price - b.bids[0].price;
}
using FeatureVector = std::array<double, 22>;
struct FeatureRow {
    std::int64_t timestamp_ns{0};
    double mid{0.0};
    double microprice{0.0};
    FeatureVector values{};
};
struct BacktestConfig {
    double entry_threshold_bps{0.8};
    double exit_threshold_bps{0.15};
    double fee_bps_per_side{4.0};
    double slippage_bps{0.2};
    int max_position{1};
};
struct BacktestResult {
    std::size_t trades{0};
    std::size_t wins{0};
    double gross_pnl{0.0};
    double fees{0.0};
    double net_pnl{0.0};
    double max_drawdown{0.0};
};
}
