/*
	This file is part of EqualizerAPO, a system-wide equalizer.
	Copyright (C) 2016  Jonas Thedering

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

#include "GUIHelper.h"
#include "Editor/CustomStyle.h"

#include <QApplication>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QPalette>
#include <QPointer>
#include <QScreen>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QWidget>

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {
GUIHelper::ThemeMode g_themeMode = GUIHelper::ThemeMode::System;

class DarkTitleBarEventFilter : public QObject
{
public:
	explicit DarkTitleBarEventFilter(QObject* parent = nullptr)
		: QObject(parent)
	{
	}

protected:
	bool eventFilter(QObject* obj, QEvent* event) override
	{
		if (event->type() == QEvent::Show || event->type() == QEvent::WinIdChange)
		{
			if (auto* w = qobject_cast<QWidget*>(obj))
			{
				if (w->isWindow() && w->testAttribute(Qt::WA_WState_Created))
					GUIHelper::applyWindowDarkTitleBar(w);
			}
		}
		return false;
	}
};

QPointer<DarkTitleBarEventFilter> g_titleBarFilter;

QPalette buildAntigravityDarkPalette()
{
	QPalette p;
	const QColor base(QStringLiteral("#0e0e13"));         // Window canvas (obsidian)
	const QColor chrome(QStringLiteral("#0b0a0f"));       // Chrome / sidebar / header
	const QColor inputBg(QStringLiteral("#0e0f14"));      // Inputs, plots, editors
	const QColor altBase(QStringLiteral("#14151c"));
	const QColor surface0(QStringLiteral("#1e2028"));     // Buttons
	const QColor surface1(QStringLiteral("#262934"));     // Subtle borders / mid
	const QColor surface2(QStringLiteral("#363946"));     // Strong borders / light rim
	const QColor shadow(QStringLiteral("#07060a"));
	const QColor text(QStringLiteral("#e4e6eb"));         // Primary text
	const QColor subtext(QStringLiteral("#9aa0ae"));      // Secondary text
	const QColor placeholder(QStringLiteral("#696e7c"));  // Placeholder / disabled
	const QColor amberFill(QStringLiteral("#d99b2e"));    // Primary warm amber fill
	const QColor amberText(QStringLiteral("#101116"));    // High-contrast dark ink on amber
	const QColor amberBright(QStringLiteral("#edb44c"));  // Bright curve / focus / accent
	const QColor amberLink(QStringLiteral("#f0be5e"));
	const QColor amberVisited(QStringLiteral("#c9943a"));

	p.setColor(QPalette::Window, base);
	p.setColor(QPalette::WindowText, text);
	p.setColor(QPalette::Base, inputBg);
	p.setColor(QPalette::AlternateBase, altBase);
	p.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#1a1b23")));
	p.setColor(QPalette::ToolTipText, text);
	p.setColor(QPalette::Text, text);
	p.setColor(QPalette::PlaceholderText, placeholder);
	p.setColor(QPalette::Button, surface0);
	p.setColor(QPalette::ButtonText, text);
	p.setColor(QPalette::BrightText, QColor(QStringLiteral("#ffffff")));
	p.setColor(QPalette::Light, surface2);
	p.setColor(QPalette::Midlight, surface1);
	p.setColor(QPalette::Mid, surface0);
	p.setColor(QPalette::Dark, chrome);
	p.setColor(QPalette::Shadow, shadow);
	p.setColor(QPalette::Highlight, amberFill);
	p.setColor(QPalette::Accent, amberBright);
	p.setColor(QPalette::HighlightedText, amberText);
	p.setColor(QPalette::Link, amberLink);
	p.setColor(QPalette::LinkVisited, amberVisited);

	p.setColor(QPalette::Disabled, QPalette::WindowText, placeholder);
	p.setColor(QPalette::Disabled, QPalette::Text, placeholder);
	p.setColor(QPalette::Disabled, QPalette::ButtonText, placeholder);
	p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(QStringLiteral("#332714")));
	p.setColor(QPalette::Disabled, QPalette::HighlightedText, QColor(QStringLiteral("#b89552")));
	p.setColor(QPalette::Disabled, QPalette::Base, QColor(QStringLiteral("#16171e")));
	p.setColor(QPalette::Disabled, QPalette::Button, QColor(QStringLiteral("#16171e")));
	return p;
}

QString buildDarkStyleSheet()
{
	const int checkSize = GUIHelper::scale(15);
	const int radioRadius = checkSize / 2;
	const int spinBtnW = GUIHelper::scale(18);
	const int spinPadR = GUIHelper::scale(20);
	const int comboDropW = GUIHelper::scale(20);
	const int comboPadR = GUIHelper::scale(24);
	const int arrowSpin = GUIHelper::scale(9);
	const int arrowCombo = GUIHelper::scale(10);
	const int scrollW = GUIHelper::scale(9);
	const int scrollHandleMin = GUIHelper::scale(24);
	const int sliderGroove = GUIHelper::scale(5);
	const int sliderHandle = GUIHelper::scale(13);
	const int sliderMargin = -GUIHelper::scale(5);
	const int sliderHandleRadius = GUIHelper::scale(7);

	QString qss = QStringLiteral(R"(
QMainWindow, QDialog {
	background-color: #0e0e13;
	color: #e4e6eb;
}
QScrollArea {
	background-color: #0e0e13;
	border: none;
}
QScrollArea > QWidget > QWidget {
	background-color: #0e0e13;
}
QMenuBar {
	background-color: #0b0a0f;
	color: #e4e6eb;
	border-bottom: 1px solid #1d1f28;
	padding: 2px 4px;
}
QMenuBar::item {
	background: transparent;
	padding: 4px 8px;
	border-radius: 5px;
}
QMenuBar::item:selected, QMenuBar::item:pressed {
	background-color: #202127;
	color: #e4e6eb;
}
QMenu {
	background-color: #16171e;
	color: #e4e6eb;
	border: 1px solid #2b2e3a;
	border-radius: 6px;
	padding: 4px;
}
QMenu::item {
	padding: 5px 24px 5px 12px;
	border-radius: 4px;
}
QMenu::item:selected {
	background-color: #d99b2e;
	color: #101116;
}
QMenu::separator {
	height: 1px;
	background-color: #22242d;
	margin: 4px 6px;
}
QToolBar {
	background: transparent;
	border: none;
	spacing: 0px;
	padding: 0px;
}
QToolBar#mainToolBar {
	background-color: #0b0a0f;
	border: none;
	border-bottom: 1px solid #1d1f28;
	spacing: 2px;
	padding: 2px 6px;
}
QToolBar#mainToolBar::separator {
	background-color: #242630;
	width: 1px;
	height: 1px;
	margin: 4px 6px;
}
CompactToolBar {
	background: transparent;
	border: none;
	spacing: 1px;
	padding: 0px;
	margin: 0px;
}
QToolButton {
	background: transparent;
	color: #e4e6eb;
	border: 1px solid transparent;
	border-radius: 5px;
	padding: 2px 4px;
}
QToolButton:hover {
	background-color: #202127;
	border-color: #2e313d;
}
QToolButton:pressed {
	background-color: #16171e;
}
QToolButton:checked {
	background-color: #d99b2e;
	border-color: #edb44c;
	color: #101116;
}
QToolButton:checked:hover {
	background-color: #f5c66b;
}
FilterTableRow QToolButton {
	background: transparent;
	border: none;
	border-radius: 4px;
	padding: 1px;
	margin: 0px;
}
FilterTableRow QToolButton:hover {
	background-color: #232630;
}
FilterTableRow QToolButton:pressed {
	background-color: #1a1c24;
}
FilterTableRow QToolButton:checked {
	background-color: #272a36;
	border: none;
}
FilterTableRow QToolButton:checked:hover {
	background-color: #2f3342;
}
GraphicEQFilterGUI QToolBar {
	background: transparent;
	border: none;
	padding: 1px 0px;
	spacing: 1px;
}
GraphicEQFilterGUI QToolButton {
	background: transparent;
	padding: 1px;
	margin: 0px;
	border: 1px solid transparent;
	border-radius: 4px;
}
GraphicEQFilterGUI QToolButton:hover {
	background-color: #202127;
	border-color: #2e313d;
}
QTabWidget::pane {
	border: none;
	border-top: 1px solid #1d1f28;
	background-color: #0e0e13;
}
QTabBar {
	background-color: #0b0a0f;
}
QTabBar::tab {
	background-color: transparent;
	color: #8e93a2;
	border: 1px solid transparent;
	border-bottom: none;
	border-top-left-radius: 6px;
	border-top-right-radius: 6px;
	padding: 5px 10px;
	margin-right: 2px;
	margin-top: 3px;
}
QTabBar::tab:hover {
	background-color: #16171e;
	color: #e4e6eb;
}
QTabBar::tab:selected {
	background-color: #14151c;
	color: #e4e6eb;
	border: 1px solid #242630;
	border-top: 2px solid #edb44c;
	border-bottom: none;
}
QTabBar::close-button {
	image: url(:/icons/dark-mode/close.svg);
	subcontrol-position: right;
	border-radius: 3px;
	padding: 2px;
	margin-left: 2px;
}
QTabBar::close-button:hover {
	background-color: #242630;
}
QDockWidget {
	color: #e4e6eb;
	titlebar-close-icon: url(:/icons/dark-mode/close.svg);
}
QDockWidget::title {
	background-color: #0b0a0f;
	color: #e4e6eb;
	padding: 5px 8px;
	border-top: 1px solid #1d1f28;
	border-bottom: 1px solid #1d1f28;
}
QGroupBox {
	border: 1px solid #242630;
	border-radius: 6px;
	margin-top: 10px;
	padding: 8px 6px 6px 6px;
	color: #e4e6eb;
}
QGroupBox::title {
	subcontrol-origin: margin;
	subcontrol-position: top left;
	left: 10px;
	padding: 0 4px;
	color: #9aa0ae;
}
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit {
	background-color: #0e0f14;
	color: #e4e6eb;
	border: 1px solid #262934;
	border-radius: 5px;
	padding: 1px 6px;
	selection-background-color: #d99b2e;
	selection-color: #101116;
}
QSpinBox, QDoubleSpinBox {
	padding-right: __SPIN_PAD_R__px;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus {
	border-color: #edb44c;
}
QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QComboBox:disabled, QPlainTextEdit:disabled {
	background-color: #16171e;
	color: #696e7c;
	border-color: #20222b;
}
QSpinBox::up-button, QDoubleSpinBox::up-button {
	subcontrol-origin: border;
	subcontrol-position: top right;
	width: __SPIN_BTN_W__px;
	background-color: #181a22;
	border-left: 1px solid #262934;
	border-bottom: 1px solid #262934;
	border-top-right-radius: 4px;
}
QSpinBox::down-button, QDoubleSpinBox::down-button {
	subcontrol-origin: border;
	subcontrol-position: bottom right;
	width: __SPIN_BTN_W__px;
	background-color: #181a22;
	border-left: 1px solid #262934;
	border-bottom-right-radius: 4px;
}
QSpinBox::up-button:hover, QDoubleSpinBox::up-button:hover,
QSpinBox::down-button:hover, QDoubleSpinBox::down-button:hover {
	background-color: #232632;
}
QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {
	image: url(:/icons/dark-mode/chevron-up.svg);
	width: __ARROW_SPIN__px;
	height: __ARROW_SPIN__px;
}
QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {
	image: url(:/icons/dark-mode/chevron-down.svg);
	width: __ARROW_SPIN__px;
	height: __ARROW_SPIN__px;
}
QComboBox {
	padding-right: __COMBO_PAD_R__px;
}
QComboBox::drop-down {
	subcontrol-origin: padding;
	subcontrol-position: top right;
	width: __COMBO_DROP_W__px;
	border-left: 1px solid #262934;
	border-top-right-radius: 4px;
	border-bottom-right-radius: 4px;
	background-color: #181a22;
}
QComboBox::drop-down:hover {
	background-color: #232632;
}
QComboBox::down-arrow {
	image: url(:/icons/dark-mode/chevron-down.svg);
	width: __ARROW_COMBO__px;
	height: __ARROW_COMBO__px;
}
QComboBox QAbstractItemView {
	background-color: #16171e;
	color: #e4e6eb;
	border: 1px solid #2f3240;
	selection-background-color: #d99b2e;
	selection-color: #101116;
	outline: none;
}
QTableWidget, QTableView, QTreeWidget, QTreeView, QListWidget, QListView {
	background-color: #0e0f14;
	color: #e4e6eb;
	gridline-color: #1e2028;
	border: 1px solid #242630;
	border-radius: 5px;
	selection-background-color: #d99b2e;
	selection-color: #101116;
}
QTableWidget::item {
	padding: 0px 2px;
}
QTreeWidget::item:hover, QTreeView::item:hover, QListWidget::item:hover, QListView::item:hover {
	background-color: #1c1e26;
}
QTableWidget::item:selected, QTableView::item:selected,
QTreeWidget::item:selected, QTreeView::item:selected,
QListWidget::item:selected, QListView::item:selected {
	background-color: #d99b2e;
	color: #101116;
}
QTableWidget QLineEdit, QTableView QLineEdit, QListView QLineEdit, QTreeView QLineEdit {
	background-color: #181a22;
	color: #f1f3f7;
	border: 1px solid #edb44c;
	border-radius: 0px;
	padding: 0px;
	margin: 0px;
	selection-background-color: #d99b2e;
	selection-color: #101116;
}
QHeaderView::section {
	background-color: #16171e;
	color: #8e93a2;
	border: none;
	border-right: 1px solid #22242d;
	border-bottom: 1px solid #22242d;
	padding: 2px 3px;
}
QTableCornerButton::section {
	background-color: #16171e;
	border: none;
}
QPushButton {
	background-color: #1e2028;
	color: #e4e6eb;
	border: 1px solid #2f3240;
	border-radius: 5px;
	padding: 3px 10px;
}
QPushButton:hover {
	background-color: #272a35;
	border-color: #5c4928;
}
QPushButton:pressed {
	background-color: #161820;
}
QPushButton:disabled {
	background-color: #16171e;
	color: #696e7c;
	border-color: #22242d;
}
QCheckBox, QRadioButton {
	color: #e4e6eb;
	spacing: 6px;
}
QCheckBox:disabled, QRadioButton:disabled {
	color: #696e7c;
}
QCheckBox::indicator {
	width: __CHECK_SIZE__px;
	height: __CHECK_SIZE__px;
	border-radius: 3px;
	border: 1px solid #3c4050;
	background-color: #0e0f14;
}
QCheckBox::indicator:hover {
	border-color: #edb44c;
}
QCheckBox::indicator:checked {
	background-color: #e5a93b;
	border-color: #f0bc58;
	image: url(:/icons/dark-mode/check.svg);
}
QRadioButton::indicator {
	width: __CHECK_SIZE__px;
	height: __CHECK_SIZE__px;
	border-radius: __RADIO_RADIUS__px;
	border: 1px solid #3c4050;
	background-color: #0e0f14;
}
QRadioButton::indicator:hover {
	border-color: #edb44c;
}
QRadioButton::indicator:checked {
	border: none;
	background-color: transparent;
	image: url(:/icons/dark-mode/radio-checked.svg);
}
QSlider::groove:horizontal {
	height: __SLIDER_GROOVE__px;
	background-color: #262934;
	border-radius: 2px;
}
QSlider::sub-page:horizontal {
	background-color: #edb44c;
	border-radius: 2px;
}
QSlider::handle:horizontal {
	background-color: #e4e6eb;
	border: 2px solid #edb44c;
	width: __SLIDER_HANDLE__px;
	height: __SLIDER_HANDLE__px;
	margin: __SLIDER_MARGIN__px 0;
	border-radius: __SLIDER_HANDLE_RADIUS__px;
}
QSlider::handle:horizontal:hover {
	background-color: #fff6e0;
	border-color: #f5c66b;
}
QSlider::handle:horizontal:disabled {
	background-color: #3b3f4f;
	border-color: #2f3240;
}
QGraphicsView {
	background-color: #0e0f14;
	border: 1px solid #242630;
	border-radius: 5px;
}
QScrollBar:vertical {
	background-color: #0b0a0f;
	width: __SCROLL_W__px;
	margin: 0px;
}
QScrollBar::handle:vertical {
	background-color: #2f3240;
	min-height: __SCROLL_MIN__px;
	border-radius: 4px;
	margin: 1px;
}
QScrollBar::handle:vertical:hover {
	background-color: #424658;
}
QScrollBar:horizontal {
	background-color: #0b0a0f;
	height: __SCROLL_W__px;
	margin: 0px;
}
QScrollBar::handle:horizontal {
	background-color: #2f3240;
	min-width: __SCROLL_MIN__px;
	border-radius: 4px;
	margin: 1px;
}
QScrollBar::handle:horizontal:hover {
	background-color: #424658;
}
QScrollBar::add-line, QScrollBar::sub-line {
	width: 0px;
	height: 0px;
	border: none;
	background: none;
}
QScrollBar::add-page, QScrollBar::sub-page {
	background: none;
}
QToolTip {
	background-color: #1a1b23;
	color: #e4e6eb;
	border: 1px solid #2f3240;
	padding: 3px 6px;
}
)");

	qss.replace(QStringLiteral("__CHECK_SIZE__"), QString::number(checkSize));
	qss.replace(QStringLiteral("__RADIO_RADIUS__"), QString::number(radioRadius));
	qss.replace(QStringLiteral("__SPIN_BTN_W__"), QString::number(spinBtnW));
	qss.replace(QStringLiteral("__SPIN_PAD_R__"), QString::number(spinPadR));
	qss.replace(QStringLiteral("__COMBO_DROP_W__"), QString::number(comboDropW));
	qss.replace(QStringLiteral("__COMBO_PAD_R__"), QString::number(comboPadR));
	qss.replace(QStringLiteral("__ARROW_SPIN__"), QString::number(arrowSpin));
	qss.replace(QStringLiteral("__ARROW_COMBO__"), QString::number(arrowCombo));
	qss.replace(QStringLiteral("__SCROLL_W__"), QString::number(scrollW));
	qss.replace(QStringLiteral("__SCROLL_MIN__"), QString::number(scrollHandleMin));
	qss.replace(QStringLiteral("__SLIDER_GROOVE__"), QString::number(sliderGroove));
	qss.replace(QStringLiteral("__SLIDER_HANDLE__"), QString::number(sliderHandle));
	qss.replace(QStringLiteral("__SLIDER_MARGIN__"), QString::number(sliderMargin));
	qss.replace(QStringLiteral("__SLIDER_HANDLE_RADIUS__"), QString::number(sliderHandleRadius));
	return qss;
}
} // namespace

QSize GUIHelper::scale(QSize size)
{
	if (qApp->testAttribute(Qt::AA_Use96Dpi))
		return size;

	qreal dpi = QGuiApplication::primaryScreen()->logicalDotsPerInchX();
	return QSize(qRound(size.width() * dpi / 96), qRound(size.height() * dpi / 96));
}

int GUIHelper::scale(double pixel)
{
	if (qApp->testAttribute(Qt::AA_Use96Dpi))
		return qRound(pixel);

	qreal dpi = QGuiApplication::primaryScreen()->logicalDotsPerInchX();
	return qRound(pixel * dpi / 96);
}

double GUIHelper::scaleZoom(double zoom)
{
	if (qApp->testAttribute(Qt::AA_Use96Dpi))
		return zoom;

	qreal dpi = QGuiApplication::primaryScreen()->logicalDotsPerInchX();
	return zoom * dpi / 96;
}

double GUIHelper::invScale(int pixel)
{
	if (qApp->testAttribute(Qt::AA_Use96Dpi))
		return pixel;

	qreal dpi = QGuiApplication::primaryScreen()->logicalDotsPerInchX();
	return pixel * 96 / dpi;
}

double GUIHelper::invScaleZoom(double zoom)
{
	if (qApp->testAttribute(Qt::AA_Use96Dpi))
		return zoom;

	qreal dpi = QGuiApplication::primaryScreen()->logicalDotsPerInchX();
	return zoom * 96 / dpi;
}

void GUIHelper::setThemeMode(ThemeMode mode)
{
	g_themeMode = mode;
}

GUIHelper::ThemeMode GUIHelper::themeMode()
{
	return g_themeMode;
}

GUIHelper::ThemeMode GUIHelper::themeModeFromString(const QString& value)
{
	const QString normalized = value.trimmed().toLower();
	if (normalized == QStringLiteral("dark"))
		return ThemeMode::Dark;
	if (normalized == QStringLiteral("light"))
		return ThemeMode::Light;
	return ThemeMode::System;
}

QString GUIHelper::themeModeToString(ThemeMode mode)
{
	switch (mode)
	{
	case ThemeMode::Dark:
		return QStringLiteral("dark");
	case ThemeMode::Light:
		return QStringLiteral("light");
	default:
		return QStringLiteral("system");
	}
}

bool GUIHelper::isDarkMode()
{
	if (g_themeMode == ThemeMode::Dark)
		return true;
	if (g_themeMode == ThemeMode::Light)
		return false;
	return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

QString GUIHelper::powerToolBarStyleSheet()
{
	const int btnSize = GUIHelper::scale(34);
	const int radius = GUIHelper::scale(10);
	const int marginV = GUIHelper::scale(1);
	const int marginH = GUIHelper::scale(2);

	if (isDarkMode())
	{
		return QStringLiteral(
			"CompactToolBar#powerToolBar {"
			" background: transparent; border: none; spacing: 0px; padding: 0px; margin: 0px; }"
			"CompactToolBar#powerToolBar QToolButton {"
			" background: transparent; border: 1px solid transparent;"
			" border-radius: %1px; padding: 0px; margin: %2px %3px;"
			" min-width: %4px; max-width: %4px; min-height: %4px; max-height: %4px; }"
			"CompactToolBar#powerToolBar QToolButton:hover {"
			" background-color: #232530; border-color: #363946; }"
			"CompactToolBar#powerToolBar QToolButton:pressed {"
			" background-color: #191b23; }"
			"CompactToolBar#powerToolBar QToolButton:checked {"
			" background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #f0bc58, stop:1 #d49424);"
			" border: 1px solid #f5ca74; }"
			"CompactToolBar#powerToolBar QToolButton:checked:hover {"
			" background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #f5c66b, stop:1 #dfa030);"
			" border-color: #fae0a0; }")
			.arg(radius).arg(marginV).arg(marginH).arg(btnSize);
	}

	return QStringLiteral(
		"CompactToolBar#powerToolBar {"
		" background: transparent; border: none; spacing: 0px; padding: 0px; margin: 0px; }"
		"CompactToolBar#powerToolBar QToolButton {"
		" background: transparent; border: 1px solid transparent;"
		" border-radius: %1px; padding: 0px; margin: %2px %3px;"
		" min-width: %4px; max-width: %4px; min-height: %4px; max-height: %4px; }"
		"CompactToolBar#powerToolBar QToolButton:hover {"
		" background-color: rgba(0, 0, 0, 14); border-color: rgba(0, 0, 0, 28); }"
		"CompactToolBar#powerToolBar QToolButton:pressed {"
		" background-color: rgba(0, 0, 0, 26); }"
		"CompactToolBar#powerToolBar QToolButton:checked {"
		" background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1a88e0, stop:1 #0067b8);"
		" border: 1px solid #00559c; }"
		"CompactToolBar#powerToolBar QToolButton:checked:hover {"
		" background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #2b94e8, stop:1 #0074ce);"
		" border-color: #005fa8; }")
		.arg(radius).arg(marginV).arg(marginH).arg(btnSize);
}

void GUIHelper::applyTheme(QApplication& app, ThemeMode mode)
{
	g_themeMode = mode;

	if (!g_titleBarFilter)
	{
		g_titleBarFilter = new DarkTitleBarEventFilter(&app);
		app.installEventFilter(g_titleBarFilter);
	}

	switch (mode)
	{
	case ThemeMode::Dark:
		app.styleHints()->setColorScheme(Qt::ColorScheme::Dark);
		break;
	case ThemeMode::Light:
		app.styleHints()->setColorScheme(Qt::ColorScheme::Light);
		break;
	case ThemeMode::System:
		app.styleHints()->unsetColorScheme();
		break;
	}

	const bool dark = isDarkMode();
	if (dark)
	{
		QStyle* base = QStyleFactory::create(QStringLiteral("fusion"));
		if (!base)
			base = app.style();
		app.setStyle(new CustomStyle(base));
		app.setPalette(buildAntigravityDarkPalette());
		app.setStyleSheet(buildDarkStyleSheet());
	}
	else
	{
		app.setStyleSheet(QString());
		app.setPalette(QPalette());
		QStyle* base = QStyleFactory::create(QStringLiteral("windows11"));
		if (!base)
			base = QStyleFactory::create(QStringLiteral("windowsvista"));
		if (!base)
			base = QStyleFactory::create(QStringLiteral("fusion"));
		if (!base)
			base = app.style();
		app.setStyle(new CustomStyle(base));
	}
}

void GUIHelper::applyWindowDarkTitleBar(QWidget* window)
{
	if (!window)
		return;

#ifdef Q_OS_WIN
	using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
	HMODULE dwmapi = GetModuleHandleW(L"dwmapi.dll");
	if (!dwmapi)
		dwmapi = LoadLibraryW(L"dwmapi.dll");
	if (!dwmapi)
		return;

	auto fn = reinterpret_cast<DwmSetWindowAttributeFn>(GetProcAddress(dwmapi, "DwmSetWindowAttribute"));
	if (!fn)
		return;

	const BOOL dark = isDarkMode() ? TRUE : FALSE;
	const HWND hwnd = reinterpret_cast<HWND>(window->winId());
	constexpr DWORD kDwmUseImmersiveDarkMode = 20;
	constexpr DWORD kDwmUseImmersiveDarkModeLegacy = 19;
	if (FAILED(fn(hwnd, kDwmUseImmersiveDarkMode, &dark, sizeof(dark))))
		fn(hwnd, kDwmUseImmersiveDarkModeLegacy, &dark, sizeof(dark));
#endif
}
