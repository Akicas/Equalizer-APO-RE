#pragma once
#include "Editor/IFilterGUI.h"
#include <QtWidgets>
class CompanderFilterGUI : public IFilterGUI
{
    Q_OBJECT
    QDoubleSpinBox *timeBox, *freq[7], *gain[7];
    QComboBox *gran, *resolution;

  public:
    CompanderFilterGUI(QString, QString);
    void store(QString &, QString &) override;
};
