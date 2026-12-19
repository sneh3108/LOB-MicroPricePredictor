#include "lob/csv.hpp"
#include "lob/features.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=3) { std::cerr<<"usage: lob_features input_l2.csv output_features.csv\n"; return 2; }
    try {
        auto books=lob::read_book_csv(argv[1]); std::vector<lob::FeatureRow> rows;
        rows.reserve(books.size()); for(const auto& b:books) rows.push_back(lob::compute_features(b));
        lob::write_feature_csv(argv[2],rows);
        std::cout<<"processed "<<rows.size()<<" snapshots\n";
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
