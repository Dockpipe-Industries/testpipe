#pragma once
#include <QWidget>
#include <functional>

QWidget *createActionSurface(QWidget *parent, std::function<void(QString)> submit);

void showCampaignActions(QWidget *surface, bool visible);
