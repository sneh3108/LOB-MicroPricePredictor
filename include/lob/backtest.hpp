#pragma once
#include "lob/types.hpp"
#include <vector>
namespace lob {
BacktestResult run_backtest(const std::vector<FeatureRow>& rows, const BacktestConfig& cfg = {});
}
