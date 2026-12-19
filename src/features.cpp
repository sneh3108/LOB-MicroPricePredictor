#include "lob/features.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace lob {
FeatureRow compute_features(const BookSnapshot& b) {
    FeatureRow out;
    out.timestamp_ns = b.timestamp_ns;
    out.mid = mid_price(b);
    const double bid = b.bids[0].price, ask = b.asks[0].price;
    const double bq = std::max(0.0, b.bids[0].qty), aq = std::max(0.0, b.asks[0].qty);
    const double denom = bq + aq;
    out.microprice = denom > 0.0 ? (ask * bq + bid * aq) / denom : out.mid;

    auto& f = out.values;
    f[0] = (bq + aq) > 0 ? (bq - aq) / (bq + aq) : 0.0; // top-level imbalance
    double bid_sum=0, ask_sum=0, weighted_bid=0, weighted_ask=0;
    double bid_decay=0, ask_decay=0, decay_sum=0;
    for (std::size_t i=0; i<kDepth; ++i) {
        const double w = 1.0 / static_cast<double>(i+1);
        bid_sum += std::max(0.0,b.bids[i].qty);
        ask_sum += std::max(0.0,b.asks[i].qty);
        weighted_bid += w*std::max(0.0,b.bids[i].qty);
        weighted_ask += w*std::max(0.0,b.asks[i].qty);
        bid_decay += std::pow(0.7,static_cast<double>(i))*std::max(0.0,b.bids[i].qty);
        ask_decay += std::pow(0.7,static_cast<double>(i))*std::max(0.0,b.asks[i].qty);
        decay_sum += std::pow(0.7,static_cast<double>(i));
    }
    f[1] = bid_sum + ask_sum > 0 ? (bid_sum-ask_sum)/(bid_sum+ask_sum) : 0.0;
    f[2] = bid_sum;
    f[3] = ask_sum;
    f[4] = bid_sum-ask_sum;
    f[5] = weighted_bid + weighted_ask > 0 ? (weighted_bid-weighted_ask)/(weighted_bid+weighted_ask) : 0.0;
    f[6] = decay_sum > 0 ? bid_decay/decay_sum : 0.0;
    f[7] = decay_sum > 0 ? ask_decay/decay_sum : 0.0;
    f[8] = spread(b);
    f[9] = out.mid > 0 ? 1e4*spread(b)/out.mid : 0.0;
    f[10] = out.mid > 0 ? 1e4*(out.microprice-out.mid)/out.mid : 0.0;
    f[11] = b.bids[0].qty;
    f[12] = b.asks[0].qty;
    f[13] = b.bids[0].qty+b.asks[0].qty;
    f[14] = b.bids[0].price-b.bids[1].price;
    f[15] = b.asks[1].price-b.asks[0].price;
    f[16] = b.bids[0].qty > 0 ? b.bids[1].qty/b.bids[0].qty : 0.0;
    f[17] = b.asks[0].qty > 0 ? b.asks[1].qty/b.asks[0].qty : 0.0;
    f[18] = b.bids[0].price > 0 ? 1e4*(b.bids[0].price-b.bids[1].price)/b.bids[0].price : 0.0;
    f[19] = b.asks[0].price > 0 ? 1e4*(b.asks[1].price-b.asks[0].price)/b.asks[0].price : 0.0;
    f[20] = bid_sum > 0 ? weighted_bid/bid_sum : 0.0;
    f[21] = ask_sum > 0 ? weighted_ask/ask_sum : 0.0;
    return out;
}
}
