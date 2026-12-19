#include "lob/csv.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iomanip>

namespace lob {
std::vector<BookSnapshot> read_book_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open input: "+path);
    std::string line;
    std::getline(in,line); // header
    std::vector<BookSnapshot> rows;
    while (std::getline(in,line)) {
        if (line.empty()) continue;
        std::stringstream ss(line); std::string cell;
        std::vector<std::string> c;
        while (std::getline(ss,cell,',')) c.push_back(cell);
        if (c.size() < 22) continue;
        BookSnapshot b;
        try {
            b.timestamp_ns=std::stoll(c[0]); b.update_id=std::stoull(c[1]);
            std::size_t k=2;
            for (auto& x:b.bids) { x.price=std::stod(c[k++]); x.qty=std::stod(c[k++]); }
            for (auto& x:b.asks) { x.price=std::stod(c[k++]); x.qty=std::stod(c[k++]); }
        } catch (...) { continue; }
        if (b.bids[0].price>0 && b.asks[0].price>=b.bids[0].price) rows.push_back(b);
    }
    return rows;
}
void write_feature_csv(const std::string& path, const std::vector<FeatureRow>& rows) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot write output: "+path);
    out << "timestamp_ns,mid,microprice";
    for(int i=0;i<22;++i) out << ",f" << i;
    out << '\n' << std::setprecision(12);
    for(const auto& r:rows) {
        out << r.timestamp_ns << ',' << r.mid << ',' << r.microprice;
        for(double x:r.values) out << ',' << x;
        out << '\n';
    }
}
std::vector<FeatureRow> read_feature_csv(const std::string& path) {
    std::ifstream in(path);
    if(!in) throw std::runtime_error("cannot open features: "+path);
    std::string line; std::getline(in,line);
    std::vector<FeatureRow> rows;
    while(std::getline(in,line)) {
        std::stringstream ss(line); std::string x; std::vector<std::string> c;
        while(std::getline(ss,x,',')) c.push_back(x);
        if(c.size()!=25) continue;
        try {
            FeatureRow r; r.timestamp_ns=std::stoll(c[0]); r.mid=std::stod(c[1]); r.microprice=std::stod(c[2]);
            for(int i=0;i<22;++i) r.values[i]=std::stod(c[i+3]);
            rows.push_back(r);
        } catch (...) {}
    }
    return rows;
}
}
