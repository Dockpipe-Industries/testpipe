#include "../sdk/cpp/report.hpp"
#include <iostream>

int main()
{
    const int freezing = (32 - 32) * 5 / 9;
    const auto status = freezing == 0 ? testpipe::Outcome::passed : testpipe::Outcome::failed;
    testpipe::Result result{"local", "freeze", status, {{"output", "0 C"}}};
    std::cout << testpipe::report("Thermal", {result}).dump() << '\n';
    return freezing == 0 ? 0 : 1;
}
