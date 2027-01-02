/*
    This file is part of EqualizerAPO, a system-wide equalizer.
    Copyright (C) 2015  Jonas Thedering

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License along
    with this program; if not, write to the Free Software Foundation, Inc.,
    51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/

#include <QFileDialog>
#include "filters/ConvolutionConfig.h"
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#include <sndfile.h>

#include "helpers/RegistryHelper.h"
#include "ConvolutionFilterGUI.h"
#include "ui_ConvolutionFilterGUI.h"

ConvolutionFilterGUI::ConvolutionFilterGUI(const QString& configPath, unsigned deviceSampleRate, unsigned deviceChannels, const QString& parameters)
	: ui(new Ui::ConvolutionFilterGUI), deviceSampleRate(deviceSampleRate), deviceChannels(deviceChannels)
{
	ui->setupUi(this);
	if (qApp && qApp->palette().color(QPalette::Window).lightness() < 128)
	{
		const QColor errorColor(QStringLiteral("#f4708a"));
		QPalette pal = ui->labelError->palette();
		pal.setColor(QPalette::Active, QPalette::WindowText, errorColor);
		pal.setColor(QPalette::Inactive, QPalette::WindowText, errorColor);
		ui->labelError->setPalette(pal);
	}

	this->configPath = configPath;
	auto config = ConvolutionConfig::parse(parameters.toStdWString());
	ui->pathLineEdit->setText(QString::fromStdWString(config.path));
	ui->mode->addItems({tr("Auto (4ch → True Stereo)"), tr("True Stereo (2×2 Matrix)"), tr("Direct (Per-Channel)")});
	ui->order->addItems({tr("LL, LR, RL, RR (Standard)"), tr("LL, RL, LR, RR (Alternate)")});
	ui->mode->setCurrentIndex(int(config.mode));
	ui->order->setCurrentIndex(int(config.layout));
	for (auto box : {ui->mode, ui->order})
		connect(box, &QComboBox::currentIndexChanged, this, [this] {
			updateFileInfo();
			emit updateModel();
		});

	updateFileInfo();
}

ConvolutionFilterGUI::~ConvolutionFilterGUI()
{
	delete ui;
}

void ConvolutionFilterGUI::store(QString& command, QString& parameters)
{
	command = "Convolution";
	ConvolutionConfig config{ui->pathLineEdit->text().toStdWString(),
		ConvolutionMode(ui->mode->currentIndex()), TrueStereoLayout(ui->order->currentIndex())};
	parameters = QString::fromStdWString(config.serialize());
}

void ConvolutionFilterGUI::on_selectFileToolButton_clicked()
{
	QFileInfo fileInfo(configPath);
	QDir configDir = fileInfo.absoluteDir();
	QString path = ui->pathLineEdit->text();
	if (path.length() > 0)
		fileInfo.setFile(configDir, path);

	QFileDialog dialog(this, tr("Select impulse response file"), fileInfo.absolutePath(), "*.wav;*.flac;*.ogg");
	dialog.setFileMode(QFileDialog::ExistingFile);
	dialog.setNameFilter(tr("Impulse response (*.wav *.flac *.ogg)"));
	if (path.length() > 0)
		dialog.selectFile(fileInfo.fileName());
	if (dialog.exec() == QDialog::Accepted)
	{
		QString absolutePath = dialog.selectedFiles().first();
		QString relativePath = configDir.relativeFilePath(absolutePath);
		if (relativePath.startsWith("../../"))
			relativePath = absolutePath;
		ui->pathLineEdit->setText(QDir::toNativeSeparators(relativePath));
		updateFileInfo();

		emit updateModel();
	}
}

void ConvolutionFilterGUI::on_pathLineEdit_editingFinished()
{
	updateFileInfo();

	emit updateModel();
}

void ConvolutionFilterGUI::updateFileInfo()
{
	bool labelsVisible = true;
	ui->processing->clear();
	QString error = "";

	QString path = ui->pathLineEdit->text();
	if (path.length() == 0)
	{
		error = tr("No file selected");
		labelsVisible = false;
	}
	else
	{
		QFileInfo fileInfo(configPath);
		QDir configDir = fileInfo.absoluteDir();
		fileInfo.setFile(configDir, path);
		if (!fileInfo.exists())
		{
			error = tr("File not found");
			labelsVisible = false;
		}
		else
		{
			path = QDir::toNativeSeparators(fileInfo.absoluteFilePath());

			ACCESS_MASK mask = GENERIC_READ;
			try
			{
				mask = RegistryHelper::getFileAccessForUser(path.toStdWString(), SECURITY_LOCAL_SERVICE_RID);
			}
			catch (RegistryException e)
			{
				// ignore
			}

			if ((mask & GENERIC_READ) != GENERIC_READ && (mask & FILE_GENERIC_READ) != FILE_GENERIC_READ)
			{
				error = tr("The file is not readable for the audio service.\nChange the file permissions or copy the file to the config directory.");
				labelsVisible = false;
			}
			else
			{
				SF_INFO info = {};
				SNDFILE* file = sf_wchar_open(path.toStdWString().c_str(), SFM_READ, &info);
				if (!file || info.samplerate <= 0)
				{
					if (file) sf_close(file);
					error = tr("Unsupported file format");
					labelsVisible = false;
				}
				else
				{
					int sampleRate = info.samplerate;
					double length = info.frames * 1000.0 / sampleRate;

					ui->labelLengthValue->setText(tr("%0 ms (%1 samples)").arg(length).arg(info.frames));
					ui->labelSampleRateValue->setText(tr("%0 Hz").arg(sampleRate));
					sf_close(file);

					auto mode = ConvolutionMode(ui->mode->currentIndex());
					QString processing = tr("Direct (Per-Channel)");
					if (info.channels == 4 && mode != ConvolutionMode::Direct && deviceChannels != 1)
					{
						if (mode == ConvolutionMode::TrueStereo || deviceChannels == 2)
							processing = tr("True Stereo (2×2 matrix on L/R)");
						else if (!deviceChannels)
							processing = tr("True Stereo for stereo streams, otherwise Direct");
					}
					QString summary = tr("%1 channels — %2").arg(info.channels).arg(processing);
					if (deviceSampleRate && std::abs(double(sampleRate) - deviceSampleRate) > 1)
						summary += tr(" — auto-resampled to %1 Hz").arg(deviceSampleRate);
					ui->processing->setText(summary);
				}
			}
		}
	}

	ui->labelLength->setVisible(labelsVisible);
	ui->labelLengthValue->setVisible(labelsVisible);
	ui->labelSampleRate->setVisible(labelsVisible);
	ui->labelSampleRateValue->setVisible(labelsVisible);
	ui->labelError->setVisible(error.length() > 0);
	ui->labelError->setText(error);
}
