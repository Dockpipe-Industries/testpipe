#pragma once
#include <string>

namespace dashboard {
bool retryable(const std::string& outcome);
bool canRun(const std::string& selected, const std::string& current, bool cancelled);
}
