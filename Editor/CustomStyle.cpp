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
#include "CustomStyle.h"
#include "Editor/helpers/GUIHelper.h"

#include <QAbstractScrollArea>
#include <QApplication>
#include <QPainter>
#include <QStyleOptionFrame>
#include <QStyleOptionSlider>
#include <algorithm>
#include <cmath>

CustomStyle::CustomStyle(QStyle* style)
	: QProxyStyle(style)
{
}

void CustomStyle::polish(QPalette& palette)
{
	QProxyStyle::polish(palette);

	if (baseStyle() && baseStyle()->objectName().compare(QStringLiteral("windows11"), Qt::CaseInsensitive) == 0)
	{
		// Backport Qt 6.9 commit b6b02a98 (QTBUG-138230 / QTBUG-135213): keep QPalette::Base opaque.
		for (QPalette::ColorGroup group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled})
		{
			QColor base = palette.color(group, QPalette::Base);
			if (base.isValid() && base.alpha() > 0 && base.alpha() < 255)
			{
				base.setAlpha(255);
				palette.setColor(group, QPalette::Base, base);
			}
		}
	}
}

void CustomStyle::polish(QWidget* widget)
{
	QProxyStyle::polish(widget);

	// Backport Qt 6.9 commit 4016fbb8 (QTBUG-139051): QWindows11Style::polish sets viewport
	// backgroundRole to Qt::transparent (0,0,0,0), which CE_ItemViewItem turns into opaque #000000
	// on inline editors via setAlpha(255). Restore the saved palette (keep _q_original_background_palette
	// intact so QWindows11Style::unpolish doesn't replace the palette with an empty one).
	if (auto* scrollArea = qobject_cast<QAbstractScrollArea*>(widget))
	{
		QWidget* vp = scrollArea->viewport();
		if (vp && vp->property("_q_original_background_palette").isValid()
			&& vp->palette().color(vp->backgroundRole()).alpha() == 0)
		{
			vp->setPalette(vp->property("_q_original_background_palette").value<QPalette>());
			if (scrollArea->frameShape() == QFrame::StyledPanel)
			{
				vp->setProperty("_eapo_original_autofill_background", vp->autoFillBackground());
				vp->setProperty("_eapo_original_styled_background", vp->testAttribute(Qt::WA_StyledBackground));
				vp->setAutoFillBackground(false);
				vp->setAttribute(Qt::WA_StyledBackground, true);
			}
		}
	}
}

void CustomStyle::unpolish(QWidget* widget)
{
	QProxyStyle::unpolish(widget);

	if (auto* scrollArea = qobject_cast<QAbstractScrollArea*>(widget))
	{
		QWidget* vp = scrollArea->viewport();
		if (vp && vp->property("_eapo_original_autofill_background").isValid())
		{
			vp->setAutoFillBackground(vp->property("_eapo_original_autofill_background").toBool());
			vp->setAttribute(Qt::WA_StyledBackground, vp->property("_eapo_original_styled_background").toBool());
			vp->setProperty("_eapo_original_autofill_background", QVariant());
			vp->setProperty("_eapo_original_styled_background", QVariant());
		}
	}
}

void CustomStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
	if (element == PE_PanelLineEdit)
	{
		if (const auto* frame = qstyleoption_cast<const QStyleOptionFrame*>(option))
		{
			QColor base = frame->palette.color(QPalette::Base);
			if (!base.isValid() || base.alpha() < 255)
			{
				QStyleOptionFrame fixed(*frame);
				if (base.isValid() && base.alpha() > 0)
					base.setAlpha(255);
				else
				{
					base = qApp ? qApp->palette().color(QPalette::Base) : QColor(Qt::white);
					base.setAlpha(255);
				}
				fixed.palette.setColor(QPalette::Base, base);
				QProxyStyle::drawPrimitive(element, &fixed, painter, widget);
				return;
			}
		}
	}

	QProxyStyle::drawPrimitive(element, option, painter, widget);
}

void CustomStyle::drawComplexControl(ComplexControl control, const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const
{
	if (control == CC_Dial && GUIHelper::isDarkMode())
	{
		if (const auto* dial = qstyleoption_cast<const QStyleOptionSlider*>(option))
		{
			const bool enabled = (dial->state & State_Enabled) != 0;
			const QRectF bounds = dial->rect;
			const qreal side = std::min(bounds.width(), bounds.height());
			const qreal strokeWidth = std::max<qreal>(2.0, GUIHelper::scale(2.8));
			const qreal indicatorWidth = std::max<qreal>(1.6, GUIHelper::scale(2.2));
			const qreal radius = std::max<qreal>(4.0, side * 0.5 - strokeWidth - 2.0);
			const QPointF center = bounds.center();
			const QRectF arcRect(center.x() - radius, center.y() - radius, radius * 2.0, radius * 2.0);

			const qreal startAngleDeg = 225.0;
			const qreal fullSpanDeg = -270.0;
			const qreal range = static_cast<qreal>(dial->maximum) - static_cast<qreal>(dial->minimum);
			const qreal ratio = range > 0.0
				? std::clamp((static_cast<qreal>(dial->sliderPosition) - static_cast<qreal>(dial->minimum)) / range, 0.0, 1.0)
				: 0.0;

			const QColor trackColor(QStringLiteral("#2f3342"));
			const QColor activeColor = enabled
				? QColor(QStringLiteral("#edb44c"))
				: QColor(QStringLiteral("#5d6272"));
			const QColor bodyFill = enabled
				? QColor(QStringLiteral("#222530"))
				: QColor(QStringLiteral("#171920"));
			const QColor bodyRim = enabled
				? QColor(QStringLiteral("#3c4052"))
				: QColor(QStringLiteral("#2b2e3a"));

			painter->save();
			painter->setRenderHint(QPainter::Antialiasing, true);

			// Background track arc
			painter->setBrush(Qt::NoBrush);
			painter->setPen(QPen(trackColor, strokeWidth, Qt::SolidLine, Qt::RoundCap));
			painter->drawArc(arcRect, qRound(startAngleDeg * 16.0), qRound(fullSpanDeg * 16.0));

			// Active value arc
			if (ratio > 0.001)
			{
				painter->setPen(QPen(activeColor, strokeWidth, Qt::SolidLine, Qt::RoundCap));
				painter->drawArc(arcRect, qRound(startAngleDeg * 16.0), qRound(fullSpanDeg * ratio * 16.0));
			}

			// Inner rotary knob body
			const qreal bodyRadius = std::max<qreal>(3.0, radius - strokeWidth - 1.5);
			painter->setPen(QPen(bodyRim, 1.0));
			painter->setBrush(bodyFill);
			painter->drawEllipse(center, bodyRadius, bodyRadius);

			// Radial indicator tick
			const qreal angleRad = (startAngleDeg + fullSpanDeg * ratio) * (3.14159265358979323846 / 180.0);
			const qreal cosA = std::cos(angleRad);
			const qreal sinA = -std::sin(angleRad);
			const QPointF p1(center.x() + cosA * bodyRadius * 0.42, center.y() + sinA * bodyRadius * 0.42);
			const QPointF p2(center.x() + cosA * bodyRadius * 0.80, center.y() + sinA * bodyRadius * 0.80);
			painter->setPen(QPen(activeColor, indicatorWidth, Qt::SolidLine, Qt::RoundCap));
			painter->drawLine(p1, p2);

			painter->restore();
			return;
		}
	}

	QProxyStyle::drawComplexControl(control, option, painter, widget);
}

int CustomStyle::pixelMetric(QStyle::PixelMetric metric, const QStyleOption* option, const QWidget* widget) const
{
	switch (metric)
	{
	case PM_ToolBarIconSize:
	case PM_TabBarIconSize:
		return GUIHelper::scale(16);
	case PM_DockWidgetTitleBarButtonMargin:
		return GUIHelper::scale(baseStyle()->pixelMetric(metric, option, widget));
	default:
		return baseStyle()->pixelMetric(metric, option, widget);
	}
}

QIcon CustomStyle::standardIcon(StandardPixmap standardIcon, const QStyleOption *option, const QWidget *widget) const
{
	if(GUIHelper::isDarkMode())
	{
		switch (standardIcon)
		{
		case QStyle::SP_ToolBarHorizontalExtensionButton :
			return QIcon(":/icons/dark-mode/toolbar-ext-h.svg");

		case QStyle::SP_ToolBarVerticalExtensionButton :
			return QIcon(":/icons/dark-mode/toolbar-ext-v.svg");

		default:
			break;
		}
	}

	return QProxyStyle::standardIcon(standardIcon, option, widget);
}
