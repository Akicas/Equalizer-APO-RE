#pragma once
#include "Editor/IFilterGUI.h"
#include <QtWidgets>
class SoundstageWidenessFilterGUI : public IFilterGUI
{
    Q_OBJECT
    QSpinBox *level;

  public:
    SoundstageWidenessFilterGUI(QString, QString);
    void store(QString &, QString &) override;
};
