#include "lob/csv.hpp"
#include "lob/arrow_export.hpp"
#include <iostream>
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"usage: lob_arrow_export features.csv output.arrow\\n";return 2;}
    try { auto rows=lob::read_feature_csv(argv[1]); lob::write_arrow_ipc(argv[2],rows);
        std::cout<<"wrote "<<rows.size()<<" rows to Arrow IPC\\n";
    } catch(const std::exception& e){std::cerr<<e.what()<<'\\n';return 1;}
}
