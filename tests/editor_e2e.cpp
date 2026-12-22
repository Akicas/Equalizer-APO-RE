#include "MainWindow.h"
#include "EditorSettings.h"
#include "guis/ConvolutionFilterGUIFactory.h"
#include <QAction>
#include "guis/CompanderFilterGUI.h"
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QApplication>
#include <QTemporaryDir>
#include <QTabWidget>
#include <QFile>
#include <QProcess>
#include <sndfile.h>

int editorSelfTest()
{
	QTemporaryDir temp;
	if (!temp.isValid()) return 1;
	qApp->setProperty("testSettingsDir", temp.path());
	struct Playback : DeviceAPOInfo
	{
		bool isDefaultDevice() const override { return true; }
		bool isInput() const override { return false; }
		unsigned getSampleRate() const override { return 44100; }
		unsigned getChannelCount() const override { return 2; }
		unsigned long getChannelMask() const override { return 3; }
	};
	std::shared_ptr<AbstractAPOInfo> playback = std::make_shared<Playback>();
	qApp->setProperty("testPlayback", QVariant::fromValue(playback));
	QTemporaryDir old;
	if (!old.isValid()) return 9;
	QFile stale(old.filePath("config.txt"));
	if (!stale.open(QIODevice::WriteOnly)) return 10;
	stale.close();
	editorSettings(EDITOR_REGPATH).setValue("openFiles", QStringList{stale.fileName()});
	editorSettings(EDITOR_REGPATH).setValue("selectedChannelMask", 63);
	QDir dir(temp.path());
	auto read = [&](QString name) {
		QFile file(dir.filePath(name));
		return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
	};
	QByteArray chain = "\xEF\xBB\xBF" "Convolution: Mode=TrueStereo File=four.wav\n"
		"Compander: Granularity=2\nLiveprog: File=test.eel\nSoundstageWideness: Level=70";
	QFile legacy(dir.filePath("config.txt")), script(dir.filePath("test.eel"));
	if (!legacy.open(QIODevice::WriteOnly) || legacy.write(chain) != chain.size() ||
		!script.open(QIODevice::WriteOnly) || script.write("desc: test\n@sample\nspl0 *= 0.5;\n") < 0) return 2;
	legacy.close();
	script.close();
	SF_INFO info = {0, 48000, 4, SF_FORMAT_WAV | SF_FORMAT_FLOAT};
	auto ir = sf_wchar_open(dir.filePath("four.wav").toStdWString().c_str(), SFM_WRITE, &info);
	float samples[128] = {1, .1f, .1f, 1};
	if (!ir || sf_writef_float(ir, samples, 32) != 32 || sf_close(ir)) return 3;

	// Private temp folders normally deny Local Service. Only expose this synthetic IR.
	if (QProcess::execute(qEnvironmentVariable("SystemRoot") + "/System32/icacls.exe",
		{QDir::toNativeSeparators(dir.filePath("four.wav")), "/grant", "*S-1-5-19:R"}) != 0) return 16;

	{
		CompanderFilterGUI gui("", "");
		QList<QDoubleSpinBox*> gains;
		for (auto box : gui.findChildren<QDoubleSpinBox*>())
			if (box->minimum() == -1.2 && box->maximum() == 1.2 && box->singleStep() == 0.05)
			{
				gains.append(box);
				box->setValue(1.0);
			}
		auto reset = gui.findChild<QPushButton*>();
		if (!reset || gains.size() != 7) return 18;
		int updates = 0;
		QObject::connect(&gui, &IFilterGUI::updateModel, [&] { ++updates; });
		reset->click();
		if (updates != 1) return 19;
		for (auto box : gains)
			if (box->value() != 0) return 20;
	}
	QByteArray saved;
	for (int pass = 0; pass < 2; ++pass)
	{
		MainWindow window(dir);
		if ((!pass && read("playback_config.txt") != chain) || !dir.exists("capture_config.txt")) return 4;
		if (!pass && !window.isEmpty()) return 11;
		window.openProfiles();
		window.show();
		auto tabs = window.findChild<QTabWidget*>("tabWidget");
		auto save = window.findChild<QAction*>("actionSave");
		if (!tabs || tabs->count() != 2 || !save) return 5;
		auto capture = tabs->widget(1)->findChild<FilterTable*>();
		if (!capture || capture->getSelectedDevice() || capture->getSelectedChannelMask()) return 12;
		auto peak = window.findChild<QLabel*>("peakGainValueLabel");
		if (!peak) return 13;
		peak->setText("stale");
		FilterTable table(&window);
		ConvolutionFilterGUIFactory factory;
		factory.initialize(&table);
		factory.startOfFile(dir.filePath("playback_config.txt"));
		for (int mask : {3, 63})
		{
			table.updateDeviceAndChannelMask(playback, mask);
			QString command = "Convolution", parameters = "four.wav";
			std::unique_ptr<IFilterGUI> gui(factory.createFilterGUI(command, parameters));
			auto summary = gui->findChild<QLabel*>("processing");
			if (!summary || !summary->text().contains("44100") ||
				summary->text().contains("True Stereo") != (mask == 3)) return 14;
		}
		for (int index : {1, 0})
		{
			tabs->setCurrentIndex(index);
			qApp->processEvents();
			if (index && !peak->text().isEmpty()) return 15;
			if (tabs->currentIndex() != index) return 6;
			auto profile = tabs->widget(index)->findChild<FilterTable*>();
			if (!profile || profile->getSelectedChannelMask() != (index ? 0 : 63)) return 21;
			save->trigger();
		}
		auto result = read("playback_config.txt");
		if (!result.startsWith("Convolution:")) return 17;
		for (auto token : {"Convolution:", "TrueStereo", "four.wav", "Compander:", "Liveprog:", "test.eel", "SoundstageWideness:", "70"})
			if (!result.contains(token)) return 7;
		if ((!pass && result == chain) || (pass && result != saved) || read("config.txt") != chain || read("capture_config.txt").contains("four.wav")) return 8;
		saved = result;
	}
	return 0;
}
