#include "SoundstageWidenessFilterGUI.h"
#include "filters/SoundstageWidenessConfig.h"
#include "ui_SoundstageWidenessFilterGUI.h"

SoundstageWidenessFilterGUI::SoundstageWidenessFilterGUI(QString text, QString path)
{
    Ui::SoundstageWidenessFilterGUI ui;
    ui.setupUi(this);
    auto grid = ui.grid;
    SoundstageWidenessConfig c(text.toStdWString());

    auto slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, 100);
    level = new QSpinBox;
    level->setRange(0, 100);
    level->setSuffix("%");
    slider->setValue(c.level);
    level->setValue(c.level);
    auto reset = new QPushButton(tr("Reset"));
    grid->addWidget(new QLabel(tr("Automatically bypassed on capture")), 3, 0, 1, 8);
    grid->addWidget(slider, 1, 0, 1, 6);
    grid->addWidget(level, 1, 6);
    grid->addWidget(reset, 1, 7);
    grid->addWidget(new QLabel(tr("0 Narrow / Mono")), 2, 0, 1, 2);
    grid->addWidget(new QLabel(tr("50 Neutral")), 2, 2, 1, 2, Qt::AlignCenter);
    grid->addWidget(new QLabel(tr("100 Wide")), 2, 4, 1, 2, Qt::AlignRight);
    connect(slider, &QSlider::valueChanged, level, &QSpinBox::setValue);
    connect(level, &QSpinBox::valueChanged, slider, &QSlider::setValue);
    connect(level, &QSpinBox::valueChanged, this, &IFilterGUI::updateModel);
    connect(reset, &QPushButton::clicked, this, [this] { level->setValue(50); });
}
void SoundstageWidenessFilterGUI::store(QString &command, QString &parameters)
{
    command = "SoundstageWideness";
    parameters = "Level=" + QString::number(level->value());
}
