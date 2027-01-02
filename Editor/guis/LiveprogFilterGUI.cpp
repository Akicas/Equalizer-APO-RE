#include "LiveprogFilterGUI.h"
#include "helpers/RegistryHelper.h"
#include "filters/LiveprogConfig.h"
#include "filters/LiveprogFilter.h"
#include "ui_LiveprogFilterGUI.h"

LiveprogFilterGUI::LiveprogFilterGUI(QString text, QString path)
{
    Ui::LiveprogFilterGUI ui;
    ui.setupUi(this);
    auto grid = ui.grid;
    LiveprogConfig c(text.toStdWString());

    base = QFileInfo(path).absolutePath();
    params = QString::fromStdWString(c.params);
    file = new QLineEdit(QString::fromStdWString(c.file));
    auto browse = new QPushButton(tr("Browse..."));
    auto reset = new QPushButton(tr("Reset Defaults"));
    description = new QLabel;
    description->setTextFormat(Qt::PlainText);
    status = new QLabel;
    form = new QFormLayout;
    grid->addWidget(file, 1, 0, 1, 6);
    grid->addWidget(browse, 1, 6);
    grid->addWidget(reset, 1, 7);
    grid->addWidget(description, 2, 0, 1, 6);
    grid->addWidget(status, 2, 6, 1, 2);
    grid->addLayout(form, 3, 0, 1, 8);
    connect(browse, &QPushButton::clicked, this, [this] {
        auto selected = QFileDialog::getOpenFileName(this, tr("Choose script"), base, tr("JamesDSP (*.eel)"));
        if (!selected.isEmpty())
        {
            auto relativePath = QDir(base).relativeFilePath(selected);
            file->setText(QDir::toNativeSeparators(relativePath.startsWith("../../") ? selected : relativePath));
            params.clear();
            refresh();
            emit updateModel();
        }
    });
    connect(file, &QLineEdit::editingFinished, this, [this] {
        refresh();
        emit updateModel();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        params.clear();
        refresh();
        emit updateModel();
    });
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, [this] {
        QTimer::singleShot(150, this, [this] {
            refresh();
            emit updateModel();
        });
    });
    refresh();
}
void LiveprogFilterGUI::refresh()
{
    while (form->rowCount())
        form->removeRow(0);
    LiveprogConfig c(L"");
    c.file = QDir(base).absoluteFilePath(file->text().trimmed()).toStdWString();
    c.params = params.toStdWString();
    if (!watcher.files().isEmpty())
        watcher.removePaths(watcher.files());
    description->clear();
    status->setStyleSheet({});
    if (file->text().trimmed().isEmpty())
    {
        status->setText(tr("No script selected"));
        return;
    }
    const bool dark = qApp && qApp->palette().color(QPalette::Window).lightness() < 128;
    const QString errorStyle = dark ? QStringLiteral("color:#f4708a") : QStringLiteral("color:#d64545");
    const QString okStyle = dark ? QStringLiteral("color:#4ade80") : QStringLiteral("color:#23864a");
    auto path = QDir::toNativeSeparators(QString::fromStdWString(c.file));
    if (!QFileInfo(path).isFile())
    {
        status->setText(tr("Script file not found"));
        status->setStyleSheet(errorStyle);
        return;
    }
    watcher.addPath(path);
    bool readable = true;
    try
    {
        auto mask = RegistryHelper::getFileAccessForUser(path.toStdWString(), SECURITY_LOCAL_SERVICE_RID);
        readable = (mask & GENERIC_READ) || (mask & FILE_GENERIC_READ) == FILE_GENERIC_READ;
    }
    catch (const RegistryException &)
    {
        // An unavailable ACL does not establish denial.
    }
    c.read();
    description->setText(QString::fromStdWString(c.description));
    LiveprogFilter probe(c);
    probe.initialize(48000, 1, {L"L", L"R"});
    bool ok = probe.error.empty();
    QString message = QString::fromStdString(probe.error);
    if (ok)
        message = tr("Compiled OK");
    else if (probe.error == checkErrorCode(0))
        message = tr("@init section not found");
    else if (probe.error == checkErrorCode(-1))
        message = tr("Syntax error at @init section");
    else if (probe.error == checkErrorCode(-2))
        message = tr("@sample section not found");
    else if (probe.error == checkErrorCode(-3))
        message = tr("Syntax error at @sample section");
    else if (probe.error == checkErrorCode(-4))
        message = tr("Execution budget exceeded at @init section");
    if (ok && !readable)
    {
        ok = false;
        message = tr("Audio service cannot read this script. Copy it to the config folder.");
    }
    status->setText(message);
    status->setStyleSheet(ok ? okStyle : errorStyle);
    for (auto &p : c.parameters)
    {
        auto box = new QDoubleSpinBox;
        int decimals = 0;
        for (double value : {p.step, p.initial, p.current})
        {
            auto text = QString::number(value, 'f', 6);
            while (text.endsWith('0')) text.chop(1);
            decimals = qMax(decimals, int(text.size() - text.indexOf('.') - 1));
        }
        box->setDecimals(decimals);
        box->setRange(p.low, p.high);
        box->setSingleStep(p.step);
        box->setValue(p.current);
        box->setObjectName(QString::fromStdWString(p.name));
        form->addRow(QString::fromStdWString((p.label.empty() ? p.name : p.label) + L" " + p.options), box);
        connect(box, &QDoubleSpinBox::valueChanged, this, [this] {
            collect();
            emit updateModel();
        });
    }
}
void LiveprogFilterGUI::collect()
{
    QStringList values;
    for (int i = 0; i < form->rowCount(); i++)
    {
        auto box = qobject_cast<QDoubleSpinBox *>(form->itemAt(i, QFormLayout::FieldRole)->widget());
        values << box->objectName() + "=" + QString::number(box->value(), 'g', 15);
    }
    params = values.join(";");
}
void LiveprogFilterGUI::store(QString &command, QString &parameters)
{
    command = "Liveprog";
    parameters = "File=\"" + file->text().trimmed() + "\"";
    if (!params.isEmpty())
        parameters += " Params=\"" + params + "\"";
}
