#include "lob/arrow_export.hpp"
#include <arrow/api.h>
#include <arrow/io/api.h>
#include <arrow/ipc/api.h>
#include <memory>
#include <stdexcept>

namespace lob {
void write_arrow_ipc(const std::string& path, const std::vector<FeatureRow>& rows) {
    arrow::Int64Builder ts; arrow::DoubleBuilder mid, micro;
    std::array<std::unique_ptr<arrow::DoubleBuilder>,22> features;
    for(auto& b:features) b=std::make_unique<arrow::DoubleBuilder>();
    for(const auto& r:rows) {
        if(!ts.Append(r.timestamp_ns).ok() || !mid.Append(r.mid).ok() || !micro.Append(r.microprice).ok())
            throw std::runtime_error("Arrow append failed");
        for(std::size_t i=0;i<22;++i) if(!features[i]->Append(r.values[i]).ok())
            throw std::runtime_error("Arrow feature append failed");
    }
    std::vector<std::shared_ptr<arrow::Field>> fields{
        arrow::field("timestamp_ns",arrow::int64()),arrow::field("mid",arrow::float64()),
        arrow::field("microprice",arrow::float64())};
    std::vector<std::shared_ptr<arrow::Array>> arrays;
    std::shared_ptr<arrow::Array> a;
    if(!ts.Finish(&a).ok()) throw std::runtime_error("Arrow finish failed"); arrays.push_back(a);
    if(!mid.Finish(&a).ok()) throw std::runtime_error("Arrow finish failed"); arrays.push_back(a);
    if(!micro.Finish(&a).ok()) throw std::runtime_error("Arrow finish failed"); arrays.push_back(a);
    for(std::size_t i=0;i<22;++i) {
        fields.push_back(arrow::field("f"+std::to_string(i),arrow::float64()));
        if(!features[i]->Finish(&a).ok()) throw std::runtime_error("Arrow finish failed"); arrays.push_back(a);
    }
    auto schema=arrow::schema(fields);
    auto table=arrow::Table::Make(schema,arrays);
    auto output_result=arrow::io::FileOutputStream::Open(path);
    if(!output_result.ok()) throw std::runtime_error(output_result.status().ToString());
    auto output=*output_result;
    auto writer_result=arrow::ipc::MakeFileWriter(output,schema);
    if(!writer_result.ok()) throw std::runtime_error(writer_result.status().ToString());
    auto writer=*writer_result;
    auto status=writer->WriteTable(*table);
    if(!status.ok()) throw std::runtime_error(status.ToString());
    if(!writer->Close().ok() || !output->Close().ok()) throw std::runtime_error("Arrow close failed");
}
}
