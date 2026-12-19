#include "lob/backtest.hpp"
#include <algorithm>
#include <cmath>

namespace lob {
BacktestResult run_backtest(const std::vector<FeatureRow>& rows, const BacktestConfig& cfg) {
    BacktestResult result;
    double position = 0.0;
    double average_entry = 0.0;
    double realized = 0.0;
    double peak_equity = 0.0;
    if (cfg.max_position <= 0 || cfg.fee_bps_per_side < 0 || cfg.slippage_bps < 0) return result;

    auto apply_fill = [&](double signed_qty, double fill_price) {
        if (signed_qty == 0.0) return;
        const double old_pos = position;
        if (old_pos == 0.0 || old_pos * signed_qty > 0.0) {
            const double new_abs = std::abs(old_pos + signed_qty);
            average_entry = (std::abs(old_pos) * average_entry + std::abs(signed_qty) * fill_price) / new_abs;
        } else {
            const double closing = std::min(std::abs(old_pos), std::abs(signed_qty));
            const double pnl_per_unit = (fill_price - average_entry) * (old_pos > 0 ? 1.0 : -1.0);
            const double pnl = closing * pnl_per_unit;
            realized += pnl;
            ++result.trades;
            if (pnl > 0.0) ++result.wins;
            if (std::abs(signed_qty) > std::abs(old_pos)) average_entry = fill_price;
        }
        position += signed_qty;
        if (std::abs(position) < 1e-12) { position = 0.0; average_entry = 0.0; }
        result.fees += std::abs(signed_qty) * fill_price * cfg.fee_bps_per_side / 10000.0;
    };

    double pending_signal = 0.0;
    bool have_pending_signal = false;
    for (const auto& row : rows) {
        if (!(row.mid > 0.0) || !std::isfinite(row.values[10])) continue;
        // Signal from the previous book update is executed against this update,
        // imposing one-observation decision latency and avoiding same-row fills.
        const double signal_bps = have_pending_signal ? pending_signal : 0.0;
        double target = position;
        if (signal_bps >= cfg.entry_threshold_bps) target = static_cast<double>(cfg.max_position);
        else if (signal_bps <= -cfg.entry_threshold_bps) target = -static_cast<double>(cfg.max_position);
        else if (std::abs(signal_bps) <= cfg.exit_threshold_bps) target = 0.0;
        const double desired = target - position;
        if (std::abs(desired) > 1e-12) {
            // Conservative top-of-book execution with a participation cap. Repeated rows
            // can fill the remainder; this approximates partial fills, not queue priority.
            const double displayed = desired > 0 ? std::max(0.0, row.values[12])
                                                  : std::max(0.0, row.values[11]);
            const double available = displayed * 0.25; // max 25% displayed top-level size
            const double qty = std::min(std::abs(desired), available);
            if (qty > 1e-12) {
                const double half_spread = std::max(0.0, row.values[8]) * 0.5;
                const double direction = desired > 0 ? 1.0 : -1.0;
                const double fill_px = row.mid + direction * (half_spread + row.mid * cfg.slippage_bps / 10000.0);
                apply_fill(direction * qty, fill_px);
            }
        }
        const double unrealized = position == 0.0 ? 0.0 : (row.mid - average_entry) * position;
        const double equity = realized + unrealized - result.fees;
        peak_equity = std::max(peak_equity, equity);
        result.max_drawdown = std::max(result.max_drawdown, peak_equity - equity);
        pending_signal = row.values[10];
        have_pending_signal = true;
    }
    if (position != 0.0 && !rows.empty() && rows.back().mid > 0.0) {
        const auto& last = rows.back();
        const double direction = position > 0 ? -1.0 : 1.0;
        const double px = last.mid + direction * (std::max(0.0, last.values[8]) * 0.5 + last.mid * cfg.slippage_bps / 10000.0);
        const double pnl = (px - average_entry) * position;
        realized += pnl; ++result.trades; if (pnl > 0.0) ++result.wins;
        result.fees += std::abs(position) * px * cfg.fee_bps_per_side / 10000.0;
        position = 0.0;
    }
    result.gross_pnl = realized;
    result.net_pnl = realized - result.fees;
    return result;
}
}
