#include "campaign_policy.hpp"
#include <stdexcept>
#include <string>
#ifdef TESTPIPE_PIPELANG
#include <Model.hpp>
#endif

namespace dashboard {
bool retryable(const std::string& outcome) {
#ifdef TESTPIPE_PIPELANG
    testpipe::CampaignPolicy policy;
    return policy.Retryable(outcome).value();
#else
    return outcome == "failed" || outcome == "timeout" || outcome == "blocked" || outcome == "unknown";
#endif
}

bool canRun(const std::string& selected, const std::string& current, bool cancelled) {
#ifdef TESTPIPE_PIPELANG
    testpipe::CampaignPolicy policy;
    return policy.CanRun(selected, current, cancelled).value();
#else
    return !cancelled && !selected.empty() && selected == current;
#endif
}
}
