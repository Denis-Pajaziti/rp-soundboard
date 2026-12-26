// src/LevelMeter.cpp
// Retro Soundboard: shows how loud voice, sounds and Spotify together go out to the others

#include "LevelMeter.h"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>

#include <algorithm>
#include <cmath>

#include "Lang.h"
#include "RetroUi.h"
#include "samples.h"

namespace
{
const int kHeight = 60;
const int kColumns = 200; // 50 ms each: 10 seconds
const int kBlocksPerColumn = 5;
const float kFloorDb = -60.0f;
const float kLoudDb = -9.0f; // peaks above: getting tight
const float kDangerDb = -3.0f; // peaks above: about to clip
const int kClipHoldMs = 3000;

float toDb(double power)
{
	return float(10.0 * std::log10(std::max(power, 1e-10)));
}

double fraction(float db)
{
	return std::max(0.0, std::min(1.0, double(db - kFloorDb) / -kFloorDb));
}

QColor levelColor(float peakDb)
{
	return peakDb >= kDangerDb ? Retro::kRed : (peakDb >= kLoudDb ? Retro::kGold : Retro::kGreen);
}
} // namespace


LevelMeter::LevelMeter(Sampler* sampler, QWidget* parent) : QWidget(parent), m_sampler(sampler)
{
	setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	setToolTip(L("What goes out to the others: your voice, sounds and Spotify together. Green is fine, yellow is getting tight, red is about to clip. How loud they hear it also depends on their own settings."));
	m_history.fill(Column(), kColumns);
	m_clock.start();
	m_timer = new QTimer(this);
	m_timer->setInterval(33);
	connect(m_timer, &QTimer::timeout, this, &LevelMeter::poll);
}


QSize LevelMeter::sizeHint() const
{
	return QSize(400, kHeight);
}


QSize LevelMeter::minimumSizeHint() const
{
	return QSize(200, kHeight);
}


void LevelMeter::setThemeMode(ThemeMode mode)
{
	m_mode = mode;
	update();
}


void LevelMeter::showEvent(QShowEvent* evt)
{
	QWidget::showEvent(evt);
	if (m_sampler)
		m_sampler->levelTap().take(); // old values from while the window was closed
	m_timer->start();
}


void LevelMeter::hideEvent(QHideEvent* evt)
{
	QWidget::hideEvent(evt);
	m_timer->stop();
}


bool LevelMeter::clipping() const
{
	return m_clock.elapsed() - m_clipMs < kClipHoldMs;
}


void LevelMeter::poll()
{
	if (!m_sampler)
		return;
	const qint64 now = m_clock.elapsed();
	const std::vector<LevelTap::Block> blocks = m_sampler->levelTap().take();
	const bool sent = m_sampler->transmitting();
	if (sent)
		m_sentMs = now;

	float peakDb = -100.0f;
	for (const LevelTap::Block& b : blocks)
	{
		const float db = toDb(double(b.peak) * b.peak);
		peakDb = std::max(peakDb, db);
		if (b.clipped && sent)
			m_clipMs = now;
		m_averageMs += (double(b.meanSquare) - m_averageMs) * (1.0 - std::exp(-0.01 / 0.4));

		m_column.peakDb = std::max(m_column.peakDb, db);
		m_column.clipped |= b.clipped;
		m_column.sent |= sent;
		if (++m_columnBlocks >= kBlocksPerColumn)
		{
			m_history.removeFirst();
			m_history.append(m_column);
			m_column = Column();
			m_columnBlocks = 0;
		}
	}
	if (!blocks.empty())
		m_dataMs = now;
	else if (now - m_dataMs > 300)
		m_averageMs *= 0.8; // TeamSpeak stopped recording
	m_averageDb = toDb(m_averageMs);

	m_barDb = std::max(peakDb, m_barDb - 1.2f); // up at once, down slowly
	if (m_barDb >= m_holdDb)
	{
		m_holdDb = m_barDb;
		m_holdMs = now;
	}
	else if (now - m_holdMs > 1200)
		m_holdDb = std::max(m_barDb, m_holdDb - 1.0f);
	update();
}


void LevelMeter::paintEvent(QPaintEvent*)
{
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing);
	const bool retro = themeIsRetro(m_mode);
	const bool dark = themeIsDark(m_mode);
	const QColor text = retro ? Retro::kText : (dark ? QColor(220, 220, 220) : QColor(30, 30, 30));
	const QColor muted = retro ? Retro::kTextMuted : (dark ? QColor(150, 150, 150) : QColor(110, 110, 110));
	const QColor track = retro ? QColor(38, 43, 61) : (dark ? QColor(90, 90, 90) : QColor(210, 210, 210));
	const qint64 now = m_clock.elapsed();
	const bool sent = now - m_sentMs < 400;
	const bool clip = clipping();

	const QRectF card = QRectF(rect()).adjusted(10, 2, -10, -2);
	QPainterPath cardPath;
	cardPath.addRoundedRect(card, 10, 10);
	p.fillPath(cardPath, retro ? QColor(22, 26, 40) : (dark ? QColor(60, 63, 65) : QColor(245, 245, 245)));
	if (clip || retro)
	{
		p.setPen(QPen(clip ? Retro::kRed : Retro::kBorder, 1));
		p.drawPath(cardPath);
	}

	// left: the last 10 seconds
	const QRectF wave(card.left() + 12, card.top() + 6, card.width() * 0.5 - 18, card.height() - 12);
	const double half = wave.height() / 2.0;
	const double columnWidth = wave.width() / kColumns;
	p.setRenderHint(QPainter::Antialiasing, false);
	QColor limit = Retro::kRed;
	limit.setAlpha(90);
	p.setPen(QPen(limit, 1, Qt::DotLine));
	for (double sign : {-1.0, 1.0})
	{
		const double y = wave.center().y() + sign * half * fraction(kDangerDb);
		p.drawLine(QPointF(wave.left(), y), QPointF(wave.right(), y));
	}
	p.setPen(Qt::NoPen);
	for (int i = 0; i < m_history.size(); i++)
	{
		const Column& c = m_history[i];
		const double h = std::max(0.5, half * fraction(c.peakDb));
		p.setBrush(!c.sent ? track : (c.clipped ? Retro::kRed : levelColor(c.peakDb)));
		p.drawRect(QRectF(wave.left() + i * columnWidth, wave.center().y() - h, columnWidth + 0.5, 2 * h));
	}
	p.setRenderHint(QPainter::Antialiasing);

	// right: verdict, number and bar
	const QRectF right(card.center().x() + 8, card.top() + 7, card.width() * 0.5 - 20, card.height() - 14);
	QString verdict;
	QColor color = text;
	if (!sent)
	{
		verdict = L("Nothing is sent");
		color = muted;
	}
	else if (clip)
	{
		verdict = L("Clipping! Too loud");
		color = Retro::kRed;
	}
	else if (m_averageDb < -55.0f)
	{
		verdict = L("Silent");
		color = muted;
	}
	else if (m_averageDb < -36.0f)
		verdict = L("Quiet");
	else if (m_averageDb > -14.0f || m_holdDb >= kDangerDb)
	{
		verdict = L("Loud");
		color = dark ? Retro::kGold : QColor(176, 112, 0);
	}
	else
	{
		verdict = L("Good level");
		color = dark ? Retro::kGreen : QColor(22, 130, 66);
	}
	QFont bold = QApplication::font();
	bold.setBold(true);
	bold.setPixelSize(13);
	QFont small = QApplication::font();
	small.setPixelSize(11);
	const QRectF top(right.left(), right.top(), right.width(), 16);
	p.setFont(small);
	p.setPen(muted);
	const QString number = m_averageDb > kFloorDb ? QString("%1 dB").arg(int(std::lround(m_averageDb))) : QString("-- dB");
	p.drawText(top, Qt::AlignVCenter | Qt::AlignRight, number);
	p.setFont(bold);
	p.setPen(color);
	p.drawText(
		top, Qt::AlignVCenter | Qt::AlignLeft,
		QFontMetrics(bold).elidedText(verdict, Qt::ElideRight, int(top.width()) - 50)
	);

	const QRectF bar(right.left(), top.bottom() + 5, right.width(), 8);
	const auto x = [&bar](float db) { return bar.left() + bar.width() * fraction(db); };
	QPainterPath barPath;
	barPath.addRoundedRect(bar, 3, 3);
	p.setClipPath(barPath);
	p.fillRect(bar, track);
	QColor danger = Retro::kRed;
	danger.setAlpha(70);
	p.fillRect(QRectF(QPointF(x(kDangerDb), bar.top()), bar.bottomRight()), danger); // clipping range
	const double level = x(m_barDb);
	const auto part = [&](float from, float to, const QColor& c) {
		const double end = std::min(level, x(to));
		if (end > x(from))
			p.fillRect(QRectF(x(from), bar.top(), end - x(from), bar.height()), sent ? c : muted);
	};
	part(kFloorDb, kLoudDb, Retro::kGreen);
	part(kLoudDb, kDangerDb, Retro::kGold);
	part(kDangerDb, 0.0f, Retro::kRed);
	if (m_holdDb > kFloorDb)
		p.fillRect(QRectF(std::min(x(m_holdDb), bar.right() - 2), bar.top(), 2, bar.height()), text);
	p.setClipping(false);

	QFont tiny = QApplication::font();
	tiny.setPixelSize(9);
	p.setFont(tiny);
	p.setPen(muted);
	for (int db : {-60, -40, -20, -9, 0})
	{
		const double center = x(float(db));
		QRectF label(center - 15, bar.bottom() + 1, 30, 11);
		int align = Qt::AlignHCenter;
		if (db == -60)
		{
			label.moveLeft(bar.left());
			align = Qt::AlignLeft;
		}
		else if (db == 0)
		{
			label.moveRight(bar.right());
			align = Qt::AlignRight;
		}
		p.drawText(label, align | Qt::AlignTop, QString::number(db));
	}
}
