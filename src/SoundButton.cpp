#include "SoundButton.h"
#include "Lang.h"
#include "main.h"
#include "ConfigModel.h"
#include "ts3log.h"

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUuid>
#include <QDrag>
#include <QStyle>
#include <QPainter>
#include <QPainterPath>
#include <QRegExp>

#include "RetroUi.h"

bool SoundButton::s_retro = false;

const QString& getButtonMime()
{
	static QString uuid = QUuid::createUuid().toString();
	return uuid;
}


SoundButton::SoundButton(QWidget* parent) :
	QPushButton(parent),
	pressing(false),
	dragging(false)
{
	setAcceptDrops(true);
	setAttribute(Qt::WA_Hover);
}


SoundButton::~SoundButton() {}


void SoundButton::dragEnterEvent(QDragEnterEvent* evt)
{
	if (evt->mimeData()->hasUrls() || evt->mimeData()->hasFormat(getButtonMime()))
	{
		m_dragOver = true;
		if (s_retro)
			update();
		else
			applyBackgroundColor(QColor(217, 70, 143));
		evt->acceptProposedAction();
	}
}


void SoundButton::dragMoveEvent(QDragMoveEvent* evt)
{
	if (evt->mimeData()->hasUrls() || evt->mimeData()->hasFormat(getButtonMime()))
		evt->acceptProposedAction();
}


void SoundButton::dragLeaveEvent(QDragLeaveEvent*)
{
	sb_disableHotkeysTemporarily(false);

	m_dragOver = false;
	pressing = false;
	dragging = false;
	applyBackgroundColor(backgroundColor);
}


void SoundButton::dropEvent(QDropEvent* evt)
{
	m_dragOver = false;
	pressing = false;
	dragging = false;
	applyBackgroundColor(backgroundColor);
	SoundButton* button = nullptr;
	if (evt->mimeData()->hasUrls())
	{
		emit fileDropped(evt->mimeData()->urls());
	}
	else if (evt->mimeData()->hasFormat(getButtonMime()) && evt->source() != this)
	{
		button = evt->mimeData()->property("sourceButton").value<SoundButton*>();
		if (button)
		{
			button->adjustSize();
			emit buttonDropped(button);
		}
	}

	QPushButton::dropEvent(evt);
}


void SoundButton::mousePressEvent(QMouseEvent* evt)
{
	// If the user has a hotkey 'switch config' bound to mouse 1 then
	// this button is actually deleted before mouseReleaseEvent is called
	// hence the clicked() signal is never emitted, resulting in silence
	// instead of a lovely sound. Disabling hotkeys while a button is pressed
	// is a workaround for this.
	sb_disableHotkeysTemporarily(true);

	pressing = true;
	dragStart = evt->pos();
	QPushButton::mousePressEvent(evt);
}


void SoundButton::mouseMoveEvent(QMouseEvent* evt)
{
	if (pressing && !dragging && (evt->pos() - dragStart).manhattanLength() > 5)
	{
		dragging = true;

		QMimeData* mimeData = new QMimeData;
		mimeData->setData(getButtonMime(), QByteArray());
		mimeData->setProperty("sourceButton", qVariantFromValue(this));

		QDrag* drag = new QDrag(this);
		drag->setMimeData(mimeData);
		drag->setPixmap(QPixmap(":/icon/img/speaker_icon_3_64.png"));
		drag->exec();
	}

	QPushButton::mouseMoveEvent(evt);
}


void SoundButton::setBackgroundColor(const QColor& color)
{
	backgroundColor = color;
	applyBackgroundColor(color);
}


void SoundButton::setRetroStyle(bool retro)
{
	s_retro = retro;
}


bool SoundButton::retroStyle()
{
	return s_retro;
}


void SoundButton::setContent(const QString& title, bool empty, Source source, const QString& hotkey)
{
	m_title = title;
	m_empty = empty;
	m_source = source;
	m_hotkey = hotkey;

	// classic themes: everything as button text ('&' would be swallowed as mnemonic marker)
	QString text = QString(title).replace('&', "&&");
	if (source == Source::Downloading)
		text += L("\n[downloading...]");
	else if (source == Source::YouTube)
		text += L("\n[YouTube]");
	if (!hotkey.isEmpty())
		text += "\n" + hotkey;
	setText(text);
	update();
}


/** Draws text word-wrapped into rect, cutting it with an ellipsis if it doesn't fit */
static void drawFittedText(QPainter& p, const QRectF& rect, const QString& text)
{
	QFontMetricsF fm(p.font());
	int flags = Qt::AlignCenter | Qt::TextWordWrap;
	// break inside words only if a single word is wider than the button
	for (const QString& word : text.split(QRegExp("\\s+"), Qt::SkipEmptyParts))
		if (fm.horizontalAdvance(word) > rect.width())
			flags |= Qt::TextWrapAnywhere;
	QString shown = text;
	auto fits = [&](const QString& s) { return fm.boundingRect(rect, flags, s).height() <= rect.height() + 0.5; };

	if (!fits(shown))
	{
		// shorten word by word, then character by character
		QStringList words = shown.split(' ', Qt::SkipEmptyParts);
		while (words.size() > 1 && !fits(words.join(' ') + QChar(0x2026)))
			words.removeLast();
		shown = words.join(' ');
		while (shown.size() > 1 && !fits(shown + QChar(0x2026)))
			shown.chop(1);
		shown += QChar(0x2026);
	}
	p.drawText(rect, flags, shown);
}


void SoundButton::paintEvent(QPaintEvent* evt)
{
	if (!s_retro)
	{
		QPushButton::paintEvent(evt);
		return;
	}

	using namespace Retro;
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	p.setRenderHint(QPainter::TextAntialiasing);

	const QRectF r = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
	const qreal radius = qMin<qreal>(10.0, r.height() / 4);
	const bool hover = (underMouse() || m_dragOver) && isEnabled();
	const bool down = isDown();
	const bool custom = backgroundColor.alpha() != 0;
	QPainterPath shape;
	shape.addRoundedRect(r, radius, radius);

	/* ---- background ---- */
	if (down)
		p.fillPath(shape, sunsetGradient(r.topLeft(), r.bottomRight()));
	else if (custom)
	{
		QLinearGradient g(r.topLeft(), r.bottomLeft());
		g.setColorAt(0, backgroundColor.lighter(hover ? 130 : 112));
		g.setColorAt(1, backgroundColor.darker(118));
		p.fillPath(shape, g);
	}
	else if (m_empty)
		p.fillPath(shape, hover ? QColor(22, 20, 38) : kSurface);
	else
	{
		QLinearGradient g(r.topLeft(), r.bottomLeft());
		g.setColorAt(0, hover ? QColor(40, 26, 62) : QColor(27, 31, 48));
		g.setColorAt(1, hover ? QColor(28, 18, 40) : QColor(19, 22, 35));
		p.fillPath(shape, g);
	}

	/* ---- border ---- */
	if (hover || down)
	{
		p.setPen(QPen(QBrush(sunsetGradient(r.topLeft(), r.topRight())), m_dragOver ? 2.5 : 1.6));
		p.drawPath(shape);
	}
	else if (m_empty && !custom)
	{
		QPen pen(QColor(46, 51, 73), 1.2, Qt::DashLine);
		pen.setDashPattern({4, 3});
		p.setPen(pen);
		p.drawPath(shape);
	}
	else
	{
		p.setPen(QPen(custom ? backgroundColor.lighter(150) : kBorder, 1));
		p.drawPath(shape);
	}

	/* ---- neon strip ---- */
	if (!m_empty && !down && r.width() > 30)
	{
		QRectF strip(r.left() + radius, r.bottom() - 3.5, r.width() - 2 * radius, 2);
		QPainterPath sp;
		sp.addRoundedRect(strip, 1, 1);
		p.fillPath(sp, sunsetGradient(strip.topLeft(), strip.topRight(), hover ? 255 : 140));
	}

	/* ---- YouTube badge ---- */
	qreal topInset = 6;
	if (m_source != Source::File && r.height() > 30)
	{
		QPixmap badge = youTubeBadge(11);
		p.setOpacity(m_source == Source::Downloading ? 0.45 : 0.9);
		p.drawPixmap(QPointF(r.right() - badge.width() - 6, r.top() + 6), badge);
		p.setOpacity(1.0);
	}

	/* ---- text ---- */
	QColor textColor = kText;
	if (custom && !down)
	{
		float brightness = 0.2126f * backgroundColor.redF() + 0.7152f * backgroundColor.greenF() +
						   0.0722f * backgroundColor.blueF();
		textColor = brightness < 0.5f ? Qt::white : QColor(20, 20, 28);
	}
	else if (down)
		textColor = Qt::white;
	if (!isEnabled())
		textColor = QColor(78, 83, 99);

	qreal bottomInset = 8;
	if (!m_hotkey.isEmpty() && r.height() > 44)
	{
		QFont hk = displayFont(11, QFont::DemiBold);
		p.setFont(hk);
		p.setPen(custom && !down ? textColor : kLavender);
		QRectF hkRect(r.left() + 6, r.bottom() - 19, r.width() - 12, 13);
		p.drawText(hkRect, Qt::AlignCenter, QFontMetricsF(hk).elidedText(m_hotkey, Qt::ElideRight, hkRect.width()));
		bottomInset = 21;
	}

	QRectF textRect = r.adjusted(8, topInset + (m_source != Source::File ? 8 : 0), -8, -bottomInset);
	if (m_empty && !custom)
	{
		p.setPen(hover ? kLavender : QColor(70, 76, 100));
		p.setFont(displayFont(qBound(14, (int)(r.height() / 3), 26), QFont::Light));
		p.drawText(textRect, Qt::AlignCenter, "+");
		return;
	}

	QFont f = displayFont(r.height() < 40 ? 12 : 14, QFont::DemiBold);
	p.setFont(f);
	p.setPen(textColor);
	QString title = m_source == Source::Downloading ? m_title + "\n" + L("loading\xE2\x80\xA6") : m_title;
	drawFittedText(p, textRect, title);
}


void SoundButton::applyBackgroundColor(const QColor& color)
{
	if (s_retro)
	{
		setStyleSheet(QString());
		update();
		return;
	}

	if (color.alpha() != 0)
	{
		float brightness = 0.2126f * color.redF() + 0.7152f * color.greenF() + 0.0722f * color.blueF();
		QColor textColor = brightness < 0.5f ? Qt::white : Qt::black;
		setStyleSheet(QString("color: %1; background-color: %2;").arg(textColor.name(), color.name()));
	}
	else
		setStyleSheet(QString());
}


void SoundButton::mouseReleaseEvent(QMouseEvent* evt)
{
	sb_disableHotkeysTemporarily(false);

	pressing = false;
	dragging = false;
	QPushButton::mouseReleaseEvent(evt);
}
