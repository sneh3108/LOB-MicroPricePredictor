#include "lob/onnx_predictor.hpp"
#include <array>
#include <stdexcept>
#include <vector>

namespace lob {
OnnxPredictor::OnnxPredictor(const std::string& path) : session(env, path.c_str(), options) {
    if (session.GetInputCount() < 1 || session.GetOutputCount() < 2)
        throw std::runtime_error("Expected XGBoost ONNX graph with input, label output and probability output");
    auto in = session.GetInputNameAllocated(0, allocator);
    // onnxmltools with zipmap=False emits label at output 0 and [N,2] probabilities at output 1.
    auto out = session.GetOutputNameAllocated(1, allocator);
    input_name = in.get(); output_name = out.get();
}
float OnnxPredictor::predict(const FeatureVector& features) {
    std::array<float, 22> input_values{};
    for (std::size_t i = 0; i < features.size(); ++i)
        input_values[i] = static_cast<float>(features[i]);
    std::array<int64_t, 2> shape{1, static_cast<int64_t>(input_values.size())};
    auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    auto tensor = Ort::Value::CreateTensor<float>(memory, input_values.data(), input_values.size(),
                                                   shape.data(), shape.size());
    const char* input_names[] = {input_name.c_str()};
    const char* output_names[] = {output_name.c_str()};
    auto result = session.Run(Ort::RunOptions{nullptr}, input_names, &tensor, 1, output_names, 1);
    if (result.empty() || !result[0].IsTensor()) throw std::runtime_error("ONNX probability output is not a tensor");
    auto info = result[0].GetTensorTypeAndShapeInfo();
    if (info.GetElementCount() < 2) throw std::runtime_error("Expected two class probabilities from ONNX model");
    return result[0].GetTensorData<float>()[1]; // P(up), class index 1
}
}
