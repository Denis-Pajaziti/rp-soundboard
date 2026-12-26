// src/NowPlayingBar.cpp
//----------------------------------
// Retro Soundboard
//----------------------------------

#include "NowPlayingBar.h"
#include "Lang.h"

#include <QApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QToolButton>
#include <cmath>

#include "RetroUi.h"
#include "samples.h"
#include "SpotifyStream.h"

namespace
{
const int kHeight = 44;
const int kButton = 28;

QString formatTime(double seconds)
{
	int s = int(std::max(0.0, seconds) + 0.5);
	if (s >= 3600)
		return QString("%1:%2:%3").arg(s / 3600).arg((s / 60) % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
	return QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
}

QPixmap loopIcon(int size, const QColor& color)
{
	const qreal dpr = 2.0;
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	qreal pw = qMax(1.5, size / 10.0);
	p.setPen(QPen(color, pw, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
	QRectF r(size * 0.15, size * 0.25, size * 0.7, size * 0.5);
	QPainterPath top;
	top.moveTo(r.left(), r.center().y());
	top.arcTo(r, 180, -180);
	QPainterPath bottom;
	bottom.moveTo(r.right(), r.center().y());
	bottom.arcTo(r, 0, -180);
	p.drawPath(top);
	p.drawPath(bottom);
	// arrow heads
	qreal a = size * 0.14;
	p.drawLine(QPointF(r.right(), r.center().y()), QPointF(r.right() - a, r.center().y() - a));
	p.drawLine(QPointF(r.right(), r.center().y()), QPointF(r.right() + a * 0.9, r.center().y() - a));
	p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.left() - a * 0.9, r.center().y() + a));
	p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.left() + a, r.center().y() + a));
	return pm;
}

QPixmap clearIcon(int size, const QColor& color)
{
	const qreal dpr = 2.0;
	QPixmap pm(int(size * dpr), int(size * dpr));
	pm.setDevicePixelRatio(dpr);
	pm.fill(Qt::transparent);
	QPainter p(&pm);
	p.setRenderHint(QPainter::Antialiasing);
	p.setPen(QPen(color, qMax(1.5, size / 10.0), Qt::SolidLine, Qt::RoundCap));
	qreal m = size * 0.3;
	p.drawLine(QPointF(m, m), QPointF(size - m, size - m));
	p.drawLine(QPointF(size - m, m), QPointF(m, size - m));
	return pm;
}
} // namespace


NowPlayingBar::NowPlayingBar(Sampler* sampler, QWidget* parent) :
	QWidget(parent),
	m_sampler(sampler)
{
	setMouseTracking(true);
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

	m_loopButton = new QToolButton(this);
	m_loopButton->setObjectName("npLoop");
	m_loopButton->setCheckable(true);
	m_loopButton->setFixedSize(kButton, kButton);
	m_loopButton->setIconSize(QSize(18, 18));
	m_loopButton->setCursor(Qt::PointingHandCursor);
	m_loopButton->setToolTip(L("Loop: repeat this sound until stopped"));
	connect(m_loopButton, &QToolButton::clicked, this, [this](bool on) {
		if (m_sampler)
			m_sampler->setLoop(on);
	});

	m_clearQueueButton = new QToolButton(this);
	m_clearQueueButton->setObjectName("npClear");
	m_clearQueueButton->setFixedSize(kButton, kButton);
	m_clearQueueButton->setIconSize(QSize(16, 16));
	m_clearQueueButton->setCursor(Qt::PointingHandCursor);
	m_clearQueueButton->setToolTip(L("Clear the queue"));
	connect(m_clearQueueButton, &QToolButton::clicked, this, [this]() {
		if (m_sampler)
			m_sampler->clearQueue();
	});

	m_timer = new QTimer(this);
	m_timer->setInterval(100);
	connect(m_timer, &QTimer::timeout, this, &NowPlayingBar::poll);
	m_timer->start();

	if (m_sampler)
	{
		connect(m_sampler, &Sampler::queueChanged, this, &NowPlayingBar::poll, Qt::QueuedConnection);
		connect(m_sampler, &Sampler::loopChanged, this, &NowPlayingBar::updateButtons, Qt::QueuedConnection);
		connect(m_sampler, &Sampler::onStartPlaying, this, &NowPlayingBar::poll, Qt::QueuedConnection);
		connect(m_sampler, &Sampler::onStopPlaying, this, &NowPlayingBar::poll, Qt::QueuedConnection);
	}
	setThemeMode(ThemeMode::Retro);
	hide();
}


QSize NowPlayingBar::sizeHint() const
{
	return QSize(400, kHeight);
}


QSize NowPlayingBar::minimumSizeHint() const
{
	return QSize(200, kHeight);
}


void NowPlayingBar::setThemeMode(ThemeMode mode)
{
	m_mode = mode;
	bool retro = themeIsRetro(mode);
	bool dark = themeIsDark(mode);
	QColor icon = retro ? Retro::kLavender : (dark ? QColor(200, 200, 200) : QColor(60, 60, 60));
	m_loopButton->setIcon(QIcon(loopIcon(18, icon)));
	m_clearQueueButton->setIcon(QIcon(clearIcon(16, icon)));
	QString base = dark ? "rgba(255,255,255,14)" : "rgba(0,0,0,10)";
	QString border = dark ? "rgba(255,255,255,40)" : "rgba(0,0,0,40)";
	setStyleSheet(QString("QToolButton { background: %1; border: 1px solid %2; border-radius: %3px; }"
						  "QToolButton:hover { border-color: #D9468F; }"
						  "QToolButton:checked { background: rgba(155, 44, 255, 90); border-color: #9B2CFF; }")
					  .arg(base, border)
					  .arg(kButton / 2));
	update();
}


void NowPlayingBar::resizeEvent(QResizeEvent* evt)
{
	QWidget::resizeEvent(evt);
	int y = (height() - kButton) / 2;
	m_loopButton->move(width() - 10 - kButton, y);
	m_clearQueueButton->move(width() - 10 - 2 * kButton - 6, y);
}


void NowPlayingBar::poll()
{
	if (!m_sampler)
		return;
	Sampler::state_e st = m_sampler->getState();
	bool active = st != Sampler::eSILENT;
	SpotifyStream* spotify = SpotifyStream::instance();
	m_stream = !active && spotify && spotify->enabled();
	if (m_stream)
	{
		m_preview = m_paused = m_dragging = false;
		m_streamSending = spotify->status() == SpotifyStream::Status::Sending;
		m_title = m_streamSending && !spotify->title().isEmpty() ? spotify->title() : QString("Spotify");
		m_next.clear();
		m_queueSize = 0;
		m_pos = m_dur = 0.0;
		switch (spotify->status())
		{
		case SpotifyStream::Status::Sending:
			m_streamText = L("Spotify is sent to the channel");
			break;
		case SpotifyStream::Status::NoSpotify:
			m_streamText = L("The Spotify app isn't running");
			break;
		case SpotifyStream::Status::Failed:
			m_streamText = L("Recording Spotify needs Windows 10 (2004) or newer");
			break;
		default:
			m_streamText = L("Waiting for music in Spotify");
			break;
		}
		m_loopButton->hide();
		m_clearQueueButton->hide();
		if (!isVisible())
			show();
		update();
		return;
	}
	if (!active)
	{
		if (isVisible())
			hide();
		return;
	}
	m_preview = st == Sampler::ePLAYING_PREVIEW;
	m_paused = st == Sampler::ePAUSED;
	m_title = Sampler::titleOf(m_sampler->currentSound());
	m_pos = m_sampler->position();
	m_dur = m_sampler->duration();
	m_queueSize = m_sampler->queueSize();
	m_next = m_sampler->nextInQueueTitle();
	updateButtons();
	if (!isVisible())
		show();
	update();
}


void NowPlayingBar::updateButtons()
{
	if (!m_sampler)
		return;
	m_loopButton->setChecked(m_sampler->loop());
	m_loopButton->setVisible(!m_preview);
	m_clearQueueButton->setVisible(m_queueSize > 0);
}


QRectF NowPlayingBar::trackRect() const
{
	qreal right = width() - 10 - kButton - 10;
	if (m_queueSize > 0)
		right -= kButton + 6;
	qreal left = qMax(width() * 0.36, 170.0);
	return QRectF(left, height() / 2.0 - 3, qMax(40.0, right - left - 92), 6);
}


double NowPlayingBar::positionAt(int x) const
{
	QRectF t = trackRect();
	double f = (x - t.left()) / t.width();
	return std::max(0.0, std::min(1.0, f)) * m_dur;
}


void NowPlayingBar::paintEvent(QPaintEvent* evt)
{
	Q_UNUSED(evt)
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	bool retro = themeIsRetro(m_mode);
	bool dark = themeIsDark(m_mode);
	QColor text = retro ? Retro::kText : (dark ? QColor(220, 220, 220) : QColor(30, 30, 30));
	QColor muted = retro ? Retro::kTextMuted : (dark ? QColor(150, 150, 150) : QColor(110, 110, 110));

	QRectF card = QRectF(rect()).adjusted(10, 2, -10, -2);
	QPainterPath cardPath;
	cardPath.addRoundedRect(card, 10, 10);
	p.fillPath(cardPath, retro ? QColor(22, 26, 40) : (dark ? QColor(60, 63, 65) : QColor(245, 245, 245)));
	if (retro)
	{
		p.setPen(QPen(QBrush(Retro::sunsetGradient(card.topLeft(), card.topRight(), 160)), 1));
		p.drawPath(cardPath);
	}

	if (m_stream)
	{
		QRectF area = card.adjusted(12, 0, -12, 0);
		p.setPen(Qt::NoPen);
		p.setBrush(m_streamSending ? Retro::kGreen : Retro::kGold);
		p.drawEllipse(QPointF(area.left() + 4, card.center().y()), 4, 4);
		area.setLeft(area.left() + 16);
		QFont font = QApplication::font();
		font.setBold(true);
		font.setPixelSize(13);
		p.setFont(font);
		p.setPen(text);
		p.drawText(
			area.adjusted(0, 4, 0, -area.height() / 2), Qt::AlignVCenter | Qt::AlignLeft,
			QFontMetrics(font).elidedText(m_title, Qt::ElideRight, int(area.width()))
		);
		font.setBold(false);
		font.setPixelSize(11);
		p.setFont(font);
		p.setPen(muted);
		p.drawText(
			area.adjusted(0, area.height() / 2, 0, -4), Qt::AlignVCenter | Qt::AlignLeft,
			QFontMetrics(font).elidedText(m_streamText, Qt::ElideRight, int(area.width()))
		);
		return;
	}

	// left: equalizer-ish state dot + title + queue
	QRectF info(card.left() + 12, card.top(), trackRect().left() - card.left() - 24, card.height());
	QColor dot = m_paused ? Retro::kGold : (m_preview ? Retro::kLavender : Retro::kGreen);
	p.setPen(Qt::NoPen);
	p.setBrush(dot);
	p.drawEllipse(QPointF(info.left() + 4, card.center().y()), 4, 4);
	info.setLeft(info.left() + 16);

	QFont titleFont = QApplication::font();
	titleFont.setBold(true);
	titleFont.setPixelSize(13);
	QFont small = QApplication::font();
	small.setPixelSize(11);
	QString state = m_preview ? L("Preview") : (m_paused ? L("Paused") : QString());
	QString title = state.isEmpty() ? m_title : state + ": " + m_title;
	QString sub = m_queueSize > 0
					  ? QString(L("Next: %1%2")).arg(m_next, m_queueSize > 1 ? QString(" (+%1)").arg(m_queueSize - 1) : "")
					  : (m_sampler && m_sampler->loop() ? QString(L("Looping")) : QString());
	p.setFont(titleFont);
	p.setPen(text);
	QFontMetrics tfm(titleFont);
	if (sub.isEmpty())
		p.drawText(info, Qt::AlignVCenter | Qt::AlignLeft, tfm.elidedText(title, Qt::ElideRight, int(info.width())));
	else
	{
		p.drawText(
			info.adjusted(0, 4, 0, -info.height() / 2), Qt::AlignVCenter | Qt::AlignLeft,
			tfm.elidedText(title, Qt::ElideRight, int(info.width()))
		);
		p.setFont(small);
		p.setPen(muted);
		QFontMetrics sfm(small);
		p.drawText(
			info.adjusted(0, info.height() / 2, 0, -4), Qt::AlignVCenter | Qt::AlignLeft,
			sfm.elidedText(sub, Qt::ElideRight, int(info.width()))
		);
	}

	// progress track
	QRectF t = trackRect();
	double pos = m_dragging ? m_dragPos : m_pos;
	double frac = m_dur > 0.0 ? std::max(0.0, std::min(1.0, pos / m_dur)) : 0.0;
	p.setPen(Qt::NoPen);
	p.setBrush(retro ? QColor(38, 43, 61) : (dark ? QColor(90, 90, 90) : QColor(210, 210, 210)));
	p.drawRoundedRect(t, 3, 3);
	if (frac > 0.0)
	{
		QRectF done(t.left(), t.top(), t.width() * frac, t.height());
		p.setBrush(QBrush(Retro::sunsetGradient(t.topLeft(), t.topRight())));
		p.drawRoundedRect(done, 3, 3);
	}
	// knob
	QPointF knob(t.left() + t.width() * frac, t.center().y());
	p.setBrush(Qt::white);
	p.setPen(QPen(Retro::kMagenta, 2));
	p.drawEllipse(knob, m_dragging ? 7 : 5.5, m_dragging ? 7 : 5.5);

	// time
	p.setFont(small);
	p.setPen(muted);
	QString time = m_dur > 0.0 ? formatTime(pos) + " / " + formatTime(m_dur) : formatTime(pos);
	p.drawText(QRectF(t.right() + 10, card.top(), 82, card.height()), Qt::AlignVCenter | Qt::AlignLeft, time);
}


void NowPlayingBar::mousePressEvent(QMouseEvent* evt)
{
	QRectF hit = trackRect().adjusted(-6, -12, 6, 12);
	if (evt->button() == Qt::LeftButton && m_dur > 0.0 && hit.contains(evt->pos()))
	{
		m_dragging = true;
		m_dragPos = positionAt(evt->pos().x());
		update();
	}
}


void NowPlayingBar::mouseMoveEvent(QMouseEvent* evt)
{
	QRectF hit = trackRect().adjusted(-6, -12, 6, 12);
	setCursor(hit.contains(evt->pos()) && m_dur > 0.0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
	if (m_dragging)
	{
		m_dragPos = positionAt(evt->pos().x());
		update();
	}
}


void NowPlayingBar::mouseReleaseEvent(QMouseEvent* evt)
{
	Q_UNUSED(evt)
	if (!m_dragging)
		return;
	m_dragging = false;
	if (m_sampler)
		m_sampler->seek(m_dragPos);
	m_pos = m_dragPos;
	update();
}
