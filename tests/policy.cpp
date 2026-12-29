#include <Model.hpp>
#include <string>

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    testpipe::CampaignPolicy policy;
    const std::string id = argv[1];
    if (id == "retry")
        return policy.Retryable("failed").value() && !policy.Retryable("passed").value() ? 0 : 1;
    if (id == "revision")
        return policy.CanRun("a", "a", false).value() && !policy.CanRun("a", "b", false).value() &&
               !policy.CanRun("a", "a", true).value() ? 0 : 1;
    return 2;
}
