#include "lob/backtest.hpp"
#include "lob/csv.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=2) { std::cerr<<"usage: lob_backtest features.csv\n"; return 2; }
    try {
        auto rows=lob::read_feature_csv(argv[1]); auto r=lob::run_backtest(rows);
        std::cout<<"rows="<<rows.size()<<"\ntrades="<<r.trades<<"\nwins="<<r.wins
                 <<"\ngross_pnl="<<r.gross_pnl<<"\nfees="<<r.fees
                 <<"\nnet_pnl="<<r.net_pnl<<"\nmax_drawdown="<<r.max_drawdown<<'\n';
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
