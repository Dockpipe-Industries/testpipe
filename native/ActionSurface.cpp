// The SDK portable export includes its own SDL entry point. Keep it private
// and use the same generated form model with the embedding host's event loop.
#define PIPELANG_NATIVE_FORM_MAIN
#define main testpipeStandaloneFormEntry
#include <ModelView.hpp>
#undef main

#include "ActionSurface.h"
#ifdef TESTPIPE_DISPLAY_SDK
#include <PipeViewSurface.h>
#else
#include "bridge/PipeViewSurface.h"
#endif

namespace {
class Actions final : private PipeViewForm, public PipeViewSurface {
public:
    Actions(QWidget *parent, std::function<void(QString)> submit)
        : PipeViewSurface(static_cast<PipeViewForm &>(*this), parent), submit(std::move(submit))
    {
        setObjectName("pipekit-actions");
        setAccessibleName(tr("Test and campaign actions"));
        setFixedWidth(500);
        showCampaign(false);
    }

    void showCampaign(bool visible)
    {
        setToolbarRows(visible ? 2 : 1, 0.75);
    }

private:
    std::function<void(QString)> submit;
    std::int64_t sequence = 0;

    void modelChanged() override
    {
        const auto current = model.snapshot();
        if (sequence == current.Sequence)
            return;
        sequence = current.Sequence;
        submit(QString::fromStdString(current.Intent));
    }
};
}

QWidget *createActionSurface(QWidget *parent, std::function<void(QString)> submit)
{
    return new Actions(parent, std::move(submit));
}

void showCampaignActions(QWidget *surface, bool visible)
{
    static_cast<Actions *>(surface)->showCampaign(visible);
}
