#include "lob/csv.hpp"
#include "lob/onnx_predictor.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"usage: lob_predict model.onnx features.csv\n";return 2;}
    try {
        lob::OnnxPredictor model(argv[1]); auto rows=lob::read_feature_csv(argv[2]);
        for(std::size_t i=0;i<rows.size();++i) {
            auto p=model.predict(rows[i].values);
            std::cout<<rows[i].timestamp_ns<<','<<p<<'\n';
        }
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
