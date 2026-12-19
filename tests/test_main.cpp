#include "lob/features.hpp"
#include "lob/backtest.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    lob::BookSnapshot b;
    b.bids[0]={99.0,10.0}; b.asks[0]={101.0,10.0};
    for(int i=1;i<5;++i){b.bids[i]={99.0-i,10.0};b.asks[i]={101.0+i,10.0};}
    auto f=lob::compute_features(b);
    assert(std::abs(f.mid-100.0)<1e-9);
    assert(std::abs(f.values[0])<1e-9);
    assert(std::abs(f.microprice-100.0)<1e-9);
    b.bids[0].qty=30;
    f=lob::compute_features(b);
    assert(f.values[0]>0);

    std::vector<lob::FeatureRow> flat(3);
    for(auto& x:flat){x.mid=100;x.values[10]=0;}
    auto no_trade=lob::run_backtest(flat);
    assert(no_trade.trades==0);

    // A positive microprice displacement enters long. Displayed ask size is
    // intentionally small, so the simulator must fill in increments.
    std::vector<lob::FeatureRow> rows(5);
    for(auto& x:rows){x.mid=100;x.values[8]=0.02;x.values[10]=1.2;x.values[12]=2.0;x.values[11]=2.0;}
    lob::BacktestConfig cfg; cfg.entry_threshold_bps=0.8; cfg.exit_threshold_bps=0.1;
    cfg.fee_bps_per_side=0.0; cfg.slippage_bps=0.0; cfg.max_position=1;
    auto partial=lob::run_backtest(rows,cfg);
    assert(partial.trades>=1);
    assert(std::isfinite(partial.net_pnl));
    std::cout<<"all tests passed\n";
}
