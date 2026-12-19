#pragma once
#include "lob/types.hpp"
#include <string>
#include <onnxruntime_cxx_api.h>
namespace lob {
class OnnxPredictor {
public:
    explicit OnnxPredictor(const std::string& path);
    float predict(const FeatureVector& features);
private:
    Ort::Env env{ORT_LOGGING_LEVEL_WARNING,"lob"};
    Ort::SessionOptions options;
    Ort::Session session{nullptr};
    Ort::AllocatorWithDefaultOptions allocator;
    std::string input_name, output_name;
};
}
