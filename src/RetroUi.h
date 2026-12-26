// src/RetroUi.h
//----------------------------------
// Retro Soundboard Source Code
// Shared look & feel helpers: logo, display font, sunset gradient, header bar
//----------------------------------

#pragma once

#include <QColor>
#include <QFont>
#include <QLinearGradient>
#include <QPixmap>
#include <QString>
#include <QWidget>

class QHBoxLayout;

namespace Retro
{
// Palette (matches the Retro Roleplay website)
const QColor kBackground(12, 14, 22); // #0C0E16
const QColor kSurface(16, 19, 29); // #10131D
const QColor kCard(22, 26, 40); // #161A28
const QColor kCardHover(29, 33, 52); // #1D2134
const QColor kBorder(38, 43, 61); // #262B3D
const QColor kText(231, 233, 238); // #E7E9EE
const QColor kTextMuted(158, 163, 174); // #9EA3AE
const QColor kLavender(201, 191, 255); // #C9BFFF
const QColor kPurple(155, 44, 255); // #9B2CFF
const QColor kPink(236, 72, 153); // #EC4899
const QColor kMagenta(217, 70, 143); // #D9468F
const QColor kOrange(255, 138, 43); // #FF8A2B
const QColor kGold(255, 193, 77); // #FFC14D
const QColor kGreen(74, 222, 128); // #4ADE80
const QColor kRed(239, 68, 68); // #EF4444

/** Purple -> pink -> orange gradient between two points */
QLinearGradient sunsetGradient(const QPointF& from, const QPointF& to, int alpha = 255);

/** Condensed display font (Barlow Condensed if installed, otherwise Bahnschrift, otherwise default) */
QFont displayFont(int pixelSize, int weight = QFont::Bold);

/** The palm tree logo in the requested size (cached, high quality scaling) */
QPixmap logo(int size);

/** White "play" icon in a circle, for the YouTube button */
QPixmap playIcon(int size, const QColor& color = Qt::white);

/** Magnifier icon, for the quick search button */
QPixmap searchIcon(int size, const QColor& color = Qt::white);

/** Outline keyboard icon, for the hotkeys button */
/** Check box for a button that is switched on and off */
QPixmap checkIcon(int size, bool checked, const QColor& color = Qt::white);

QPixmap keyboardIcon(int size, const QColor& color = Qt::white);

/** Small YouTube badge (red rounded rect with white triangle) */
QPixmap youTubeBadge(int height);


/**
 * Brand bar used on top of the soundboard and the YouTube window: logo, gradient "RETRO" wordmark, a subtitle and
 * room for widgets on the right side (add them to trailingLayout()).
 */
class Header : public QWidget
{
	Q_OBJECT

  public:
	Header(const QString& subtitle, QWidget* parent = nullptr);

	QHBoxLayout* trailingLayout() const
	{
		return m_trailing;
	}
	void setSubtitle(const QString& subtitle);

	QSize sizeHint() const override;
	QSize minimumSizeHint() const override;

  protected:
	void paintEvent(QPaintEvent* evt) override;

  private:
	int brandWidth() const;

	QString m_subtitle;
	QHBoxLayout* m_trailing;
};
} // namespace Retro
