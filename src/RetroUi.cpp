// src/RetroUi.cpp
//----------------------------------
// Retro Soundboard Source Code
// Shared look & feel helpers: logo, display font, sunset gradient, header bar
//----------------------------------

#include "RetroUi.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>

namespace Retro
{

QLinearGradient sunsetGradient(const QPointF& from, const QPointF& to, int alpha)
{
	QLinearGradient g(from, to);
	QColor a(124, 31, 214, alpha), b(217, 70, 143, alpha), c(224, 96, 26, alpha);
	g.setColorAt(0.0, a);
	g.setColorAt(0.5, b);
	g.setColorAt(1.0, c);
	return g;
}


static QString displayFamily()
{
	static QString family;
	static bool resolved = false;
	if (resolved)
		return family;
	resolved = true;

	const QStringList families = QFontDatabase().families();
	for (const char* candidate :
		 {"Barlow Condensed", "Bahnschrift SemiBold SemiConden", "Bahnschrift SemiCondensed", "Bahnschrift",
		  "Segoe UI"})
	{
		if (families.contains(candidate, Qt::CaseInsensitive))
		{
			family = candidate;
			break;
		}
	}
	return family;
}


QFont displayFont(int pixelSize, int weight)
{
	QFont f;
	QString family = displayFamily();
	if (!family.isEmpty())
		f.setFamily(family);
	f.setPixelSize(pixelSize);
	f.setWeight(weight);
	f.setStyleStrategy(QFont::PreferAntialias);
	return f;
}


QPixmap logo(int size)
{
	static QHash<int, QPixmap> cache;
	auto it = cache.find(size);
	if (it != cache.end())
		return it.value();

	QPixmap src(":/icon/img/retro_logo_256.png");
	QPixmap pm = src.isNull() ? QPixmap() : src.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	cache.insert(size, pm);
	return pm;
}


QPixmap playIcon(int size, const QColor& color)
{
	QPixmap pm(size, size);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QPen pen(color, qMax(1.5, size / 11.0));
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);
	qreal m = pen.widthF() / 2 + 0.5;
	p.drawEllipse(QRectF(m, m, size - 2 * m, size - 2 * m));
	QPainterPath tri;
	qreal cx = size / 2.0 + size * 0.05, cy = size / 2.0, r = size * 0.22;
	tri.moveTo(cx - r * 0.8, cy - r);
	tri.lineTo(cx + r, cy);
	tri.lineTo(cx - r * 0.8, cy + r);
	tri.closeSubpath();
	p.fillPath(tri, color);
	return pm;
}


QPixmap searchIcon(int size, const QColor& color)
{
	const qreal dpr = 2.0;
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	qreal pw = qMax(1.6, size / 9.0);
	p.setPen(QPen(color, pw, Qt::SolidLine, Qt::RoundCap));
	p.setBrush(Qt::NoBrush);
	qreal r = size * 0.3;
	QPointF c(size * 0.43, size * 0.43);
	p.drawEllipse(c, r, r);
	p.drawLine(QPointF(c.x() + r * 0.72, c.y() + r * 0.72), QPointF(size * 0.86, size * 0.86));
	return pm;
}


QPixmap checkIcon(int size, bool checked, const QColor& color)
{
	const qreal dpr = 2.0;
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	QRectF box(1.5, 1.5, size - 3.0, size - 3.0);
	p.setPen(QPen(checked ? kGreen : color, 1.5));
	p.setBrush(checked ? QBrush(kGreen) : QBrush(Qt::NoBrush));
	p.drawRoundedRect(box, size * 0.2, size * 0.2);
	if (checked)
	{
		p.setPen(QPen(QColor(14, 16, 24), size / 7.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		QPainterPath tick;
		tick.moveTo(size * 0.28, size * 0.52);
		tick.lineTo(size * 0.44, size * 0.68);
		tick.lineTo(size * 0.73, size * 0.34);
		p.setBrush(Qt::NoBrush);
		p.drawPath(tick);
	}
	return pm;
}


QPixmap keyboardIcon(int size, const QColor& color)
{
	const qreal dpr = 2.0; // draw sharp on high dpi screens
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	qreal pw = qMax(1.2, size / 13.0);
	p.setPen(QPen(color, pw));
	p.setBrush(Qt::NoBrush);
	QRectF body(pw / 2 + 0.5, size * 0.22, size - pw - 1, size * 0.58);
	p.drawRoundedRect(body, size * 0.12, size * 0.12);

	// two rows of keys and a space bar
	p.setPen(Qt::NoPen);
	p.setBrush(color);
	qreal key = size * 0.1;
	qreal gap = (body.width() - 2 * size * 0.12 - 4 * key) / 3.0;
	for (int row = 0; row < 2; row++)
		for (int i = 0; i < 4; i++)
			p.drawRect(QRectF(body.left() + size * 0.12 + i * (key + gap), body.top() + size * 0.1 + row * key * 1.7, key, key));
	p.drawRoundedRect(
		QRectF(body.left() + body.width() * 0.28, body.bottom() - size * 0.17, body.width() * 0.44, key * 0.9), 1, 1
	);
	return pm;
}


QPixmap youTubeBadge(int height)
{
	int width = height * 10 / 7;
	QPixmap pm(width, height);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(Qt::NoPen);
	p.setBrush(QColor(230, 33, 23));
	p.drawRoundedRect(QRectF(0, 0, width, height), height * 0.28, height * 0.28);
	QPainterPath tri;
	qreal cx = width / 2.0 + 0.5, cy = height / 2.0, r = height * 0.22;
	tri.moveTo(cx - r, cy - r * 1.1);
	tri.lineTo(cx + r * 1.2, cy);
	tri.lineTo(cx - r, cy + r * 1.1);
	tri.closeSubpath();
	p.fillPath(tri, Qt::white);
	return pm;
}


/* ------------------------------------------------------------------------------------------------------------ */
/* Header                                                                                                         */
/* ------------------------------------------------------------------------------------------------------------ */

#define HEADER_HEIGHT 58

Header::Header(const QString& subtitle, QWidget* parent) :
	QWidget(parent),
	m_subtitle(subtitle)
{
	setObjectName("retroHeader");
	setAttribute(Qt::WA_StyledBackground, false);
	setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

	// The header always uses the retro look, whatever theme the rest of the window has
	setStyleSheet(
		"QPushButton#accentButton {"
		"  background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #7C1FD6, stop:0.5 #D9468F, stop:1 #E0601A);"
		"  border: none; border-radius: 15px; color: #FFFFFF; font-weight: bold; padding: 5px 9px;"
		"}"
		"QPushButton#accentButton:hover {"
		"  background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #9B2CFF, stop:0.5 #EC4899, stop:1 #FF8A2B);"
		"}"
		"QPushButton#accentButton:pressed { background-color: #7C1FD6; }"
		"QPushButton#ghostButton {"
		"  background-color: rgba(255, 255, 255, 14); border: 1px solid rgba(255, 255, 255, 40);"
		"  border-radius: 15px; color: #E7E9EE; font-weight: bold; padding: 5px 8px;"
		"}"
		"QPushButton#ghostButton:hover { background-color: rgba(155, 44, 255, 50); border-color: #9B2CFF; }"
		"QPushButton#ghostButton:checked { background-color: rgba(52, 211, 153, 40); border-color: #34D399; }"
		"QPushButton#ghostButton:pressed { background-color: rgba(155, 44, 255, 90); }"
		"QPushButton#themeButton {"
		"  background-color: rgba(255, 255, 255, 14); border: 1px solid rgba(255, 255, 255, 34);"
		"  border-radius: 15px; padding: 0px;"
		"}"
		"QPushButton#themeButton:hover { background-color: rgba(217, 70, 143, 50); border-color: #D9468F; }"
		"QToolTip { background-color: #161A28; color: #E7E9EE; border: 1px solid #9B2CFF; padding: 4px 6px; }"
	);

	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->setContentsMargins(brandWidth() + 18, 10, 12, 12);
	layout->setSpacing(8);
	layout->addStretch(1);
	m_trailing = new QHBoxLayout();
	m_trailing->setSpacing(8);
	layout->addLayout(m_trailing);
}


void Header::setSubtitle(const QString& subtitle)
{
	m_subtitle = subtitle;
	update();
}


int Header::brandWidth() const
{
	QFontMetrics big(displayFont(30, QFont::Black));
	QFont subFont = displayFont(11, QFont::DemiBold);
	subFont.setLetterSpacing(QFont::AbsoluteSpacing, 3);
	QFontMetrics small(subFont);
	int textWidth = qMax(big.horizontalAdvance("RETRO"), small.horizontalAdvance(m_subtitle.toUpper()));
	return 12 + (HEADER_HEIGHT - 14) + 10 + textWidth;
}


QSize Header::sizeHint() const
{
	return QSize(brandWidth() + 200, HEADER_HEIGHT);
}


QSize Header::minimumSizeHint() const
{
	return QSize(brandWidth() + 20, HEADER_HEIGHT);
}


void Header::paintEvent(QPaintEvent*)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::SmoothPixmapTransform);
	const QRectF r = rect();

	// night sky
	QLinearGradient sky(r.topLeft(), r.bottomLeft());
	sky.setColorAt(0.0, QColor(26, 16, 48));
	sky.setColorAt(1.0, kBackground);
	p.fillRect(r, sky);

	// purple glow behind the brand, orange glow on the far right
	QRadialGradient glow(QPointF(70, r.height() * 0.2), 170);
	glow.setColorAt(0.0, QColor(155, 44, 255, 70));
	glow.setColorAt(1.0, QColor(155, 44, 255, 0));
	p.fillRect(r, glow);
	QRadialGradient glow2(QPointF(r.width() - 40, r.height()), 220);
	glow2.setColorAt(0.0, QColor(224, 96, 26, 40));
	glow2.setColorAt(1.0, QColor(224, 96, 26, 0));
	p.fillRect(r, glow2);

	// neon line at the bottom
	QRectF line(0, r.height() - 2, r.width(), 2);
	p.fillRect(line, sunsetGradient(line.topLeft(), line.topRight()));
	QRectF lineGlow(0, r.height() - 6, r.width(), 4);
	p.fillRect(lineGlow, sunsetGradient(lineGlow.topLeft(), lineGlow.topRight(), 40));

	// logo with a soft glow
	const int logoSize = HEADER_HEIGHT - 14;
	const int logoX = 12, logoY = (HEADER_HEIGHT - 2 - logoSize) / 2;
	p.setOpacity(0.35);
	p.drawPixmap(QRect(logoX - 3, logoY - 3, logoSize + 6, logoSize + 6), logo(logoSize + 6));
	p.setOpacity(1.0);
	p.drawPixmap(logoX, logoY, logo(logoSize));

	// "RETRO" wordmark
	QFont big = displayFont(30, QFont::Black);
	QFontMetricsF bigFm(big);
	const qreal textX = logoX + logoSize + 10;
	const qreal baseline = 6 + bigFm.ascent() * 0.92;
	QPainterPath word;
	word.addText(QPointF(textX, baseline), big, "RETRO");

	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(236, 72, 153, 60), 6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.drawPath(word);
	p.setPen(QPen(QColor(40, 10, 60), 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	p.drawPath(word);

	QRectF wb = word.boundingRect();
	QLinearGradient fill(wb.topLeft(), wb.bottomLeft());
	fill.setColorAt(0.0, kGold);
	fill.setColorAt(0.45, kOrange);
	fill.setColorAt(0.75, kPink);
	fill.setColorAt(1.0, kPurple);
	p.setPen(Qt::NoPen);
	p.setBrush(fill);
	p.drawPath(word);
	p.setBrush(Qt::NoBrush);
	p.setPen(QPen(QColor(255, 255, 255, 70), 0.8));
	p.drawPath(word);

	// subtitle
	QFont sub = displayFont(11, QFont::DemiBold);
	sub.setLetterSpacing(QFont::AbsoluteSpacing, 3);
	p.setFont(sub);
	p.setPen(kLavender);
	p.drawText(QPointF(textX + 1, baseline + QFontMetricsF(sub).ascent() + 3), m_subtitle.toUpper());
}

} // namespace Retro
