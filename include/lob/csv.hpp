#pragma once
#include "lob/types.hpp"
#include <string>
#include <vector>
namespace lob {
std::vector<BookSnapshot> read_book_csv(const std::string& path);
void write_feature_csv(const std::string& path, const std::vector<FeatureRow>& rows);
std::vector<FeatureRow> read_feature_csv(const std::string& path);
}
