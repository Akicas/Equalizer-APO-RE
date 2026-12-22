#include "CompanderFilterGUI.h"
#include <QSignalBlocker>
#include "filters/CompanderConfig.h"
#include "ui_CompanderFilterGUI.h"

CompanderFilterGUI::CompanderFilterGUI(QString text, QString path)
{
    Ui::CompanderFilterGUI ui;
    ui.setupUi(this);
    auto grid = ui.grid;
    CompanderConfig c(text.toStdWString());

    auto spin = [&](int row, int col, double lo, double hi, double v, int digits) {
        auto box = new QDoubleSpinBox;
        box->setDecimals(digits);
        box->setRange(lo, hi);
        box->setSingleStep(digits ? .01 : 1);
        box->setValue(v);
        grid->addWidget(box, row, col);
        connect(box, &QDoubleSpinBox::valueChanged, this, &IFilterGUI::updateModel);
        return box;
    };
    grid->addWidget(new QLabel(tr("Time (s)")), 1, 0);
    timeBox = spin(1, 1, .001, 10, c.time, 3);
    auto selector = [&](int col, QString title, QStringList labels, int index) {
        grid->addWidget(new QLabel(title), 1, col);
        auto combo = new QComboBox;
        combo->addItems(labels);
        combo->setCurrentIndex(index);
        grid->addWidget(combo, 1, col + 1);
        connect(combo, &QComboBox::currentIndexChanged, this, &IFilterGUI::updateModel);
        return combo;
    };
    gran = selector(2, tr("Granularity"),
        {tr("0 — Very Coarse"), tr("1 — Coarse"), tr("2 — Medium"), tr("3 — Fine"), tr("4 — Very Fine")}, c.granularity);
    resolution = selector(4, tr("TF resolution"),
        {tr("0 — STFT"), tr("1 — CWT"), tr("2 — CWT-STFT"), tr("3 — Time-Domain Gammatone")}, c.resolution);
    grid->addWidget(new QLabel(tr("Frequency (Hz)")), 2, 0);
    grid->addWidget(new QLabel(tr("Ratio (-1.2..1.2)")), 3, 0);
    for (int i = 0; i < 7; i++)
    {
        freq[i] = spin(2, i + 1, 20, 20000, c.freq[i], 1);
        freq[i]->setSingleStep(1);
        gain[i] = spin(3, i + 1, -1.2, 1.2, c.gain[i], 2);
        gain[i]->setSingleStep(0.05);
    }
    auto reset = new QPushButton(tr("Reset to Flat"));
    grid->addWidget(reset, 1, 6, 1, 2);
    connect(reset, &QPushButton::clicked, this, [this] {
        for (auto box : gain)
        {
            QSignalBlocker blocker(box);
            box->setValue(0);
        }
        emit updateModel();
    });
}
void CompanderFilterGUI::store(QString &command, QString &parameters)
{
    command = "Compander";
    CompanderConfig config(L"");
    config.time = timeBox->value();
    config.granularity = gran->currentIndex();
    config.resolution = resolution->currentIndex();
    for (int i = 0; i < 7; i++)
    {
        config.freq[i] = freq[i]->value();
        config.gain[i] = gain[i]->value();
    }
    parameters = QString::fromStdWString(config.serialize());
}
