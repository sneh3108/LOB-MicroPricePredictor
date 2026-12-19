#pragma once
#include "lob/types.hpp"
#include <string>
#include <vector>
namespace lob { void write_arrow_ipc(const std::string& path, const std::vector<FeatureRow>& rows); }
