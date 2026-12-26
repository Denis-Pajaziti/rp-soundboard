// src/SoundView.cpp
//----------------------------------
// RP Soundboard Source Code
// Copyright (c) 2015 Marius Graefe
// All rights reserved
// Contact: rp_soundboard@mgraefe.de
//----------------------------------
// Retro Soundboard: interactive waveform


#include <QPainter>
#include <QMouseEvent>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include "SoundView.h"
#include "Lang.h"
#include "SampleVisualizerThread.h"
#include "RetroUi.h"

namespace
{
const int kBins = 1024;
const int kTimeLabelHeight = 16;
const int kGrab = 8; // px around a marker that grabs it

QString formatTime(double s)
{
	if (s < 0)
		s = 0;
	int ms = int(std::fmod(s, 1.0) * 10);
	int sec = int(s);
	return QString("%1:%2.%3").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0')).arg(ms);
}
} // namespace


SoundView::SoundView(QWidget* parent /*= nullptr*/) :
	QWidget(parent),
	m_timer(new QTimer(this)),
	m_drawnBins(0)
{
	connect(m_timer, SIGNAL(timeout()), this, SLOT(onTimer()));
	setMouseTracking(true);
	setMinimumHeight(90);
	setToolTip(L("Drag the markers to choose the part that plays"));
}


QSize SoundView::sizeHint() const
{
	return QSize(400, 110);
}


QRectF SoundView::waveRect() const
{
	return QRectF(1, 1, width() - 2, height() - 2 - kTimeLabelHeight);
}


double SoundView::songLength() const
{
	double len = SampleVisualizerThread::GetInstance().fileLength();
	return len > 0.0 ? len : 1.0;
}


double SoundView::timeAt(double x) const
{
	QRectF r = waveRect();
	return std::max(0.0, std::min(1.0, (x - r.left()) / r.width())) * songLength();
}


double SoundView::xAt(double seconds) const
{
	QRectF r = waveRect();
	return r.left() + std::max(0.0, std::min(1.0, seconds / songLength())) * r.width();
}


void SoundView::currentCrop(double* start, double* end) const
{
	if (m_drag != NoHandle)
	{
		*start = m_dragStart;
		*end = m_dragEnd;
		return;
	}
	double len = songLength();
	*start = m_soundInfo.getStartTime();
	double playTime = m_soundInfo.getPlayTime();
	*end = playTime > 0.0 ? std::min(len, *start + playTime) : len;
}


void SoundView::paintEvent(QPaintEvent* evt)
{
	Q_UNUSED(evt)
	QPainter painter(this);
	painter.setRenderHint(QPainter::Antialiasing, true);
	QRectF r = waveRect();

	// background
	painter.setPen(QColor(38, 43, 61));
	painter.setBrush(QColor(16, 19, 29));
	painter.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 6, 6);

	double start, end;
	currentCrop(&start, &end);
	double xs = xAt(start), xe = xAt(end);

	// waveform: bright inside the selection, dim outside
	painter.save();
	painter.setPen(Qt::NoPen);
	painter.setClipRect(QRectF(xs, r.top(), xe - xs, r.height()));
	painter.setBrush(QBrush(Retro::sunsetGradient(QPointF(r.left(), 0), QPointF(r.right(), 0))));
	drawWaves(&painter);
	painter.setClipRect(QRectF(r.left(), r.top(), xs - r.left(), r.height()));
	painter.setBrush(QColor(90, 94, 110));
	drawWaves(&painter);
	painter.setClipRect(QRectF(xe, r.top(), r.right() - xe, r.height()));
	drawWaves(&painter);
	painter.restore();

	// selection frame
	painter.setPen(Qt::NoPen);
	painter.setBrush(QColor(155, 44, 255, 28));
	painter.drawRect(QRectF(xs, r.top() + 1, xe - xs, r.height() - 2));

	// markers with grips
	auto drawMarker = [&](double x, bool active) {
		QColor c = active ? QColor(255, 255, 255) : Retro::kOrange;
		painter.setPen(QPen(c, 2));
		painter.drawLine(QPointF(x, r.top() + 1), QPointF(x, r.bottom() - 1));
		painter.setPen(Qt::NoPen);
		painter.setBrush(c);
		QRectF grip(x - 5, r.center().y() - 10, 10, 20);
		painter.drawRoundedRect(grip, 3, 3);
		painter.setPen(QPen(QColor(16, 19, 29), 1));
		painter.drawLine(QPointF(x - 1.5, grip.top() + 5), QPointF(x - 1.5, grip.bottom() - 5));
		painter.drawLine(QPointF(x + 1.5, grip.top() + 5), QPointF(x + 1.5, grip.bottom() - 5));
	};
	drawMarker(xs, m_drag == StartHandle);
	drawMarker(xe, m_drag == EndHandle);

	// playhead while previewing
	if (m_playhead >= 0.0)
	{
		double x = xAt(m_playhead);
		painter.setPen(QPen(Retro::kGreen, 2));
		painter.drawLine(QPointF(x, r.top() + 1), QPointF(x, r.bottom() - 1));
	}

	// time labels
	QFont f = font();
	f.setPixelSize(11);
	painter.setFont(f);
	painter.setPen(QColor(158, 163, 174));
	QRectF labels(r.left(), r.bottom() + 2, r.width(), kTimeLabelHeight - 2);
	QString s = formatTime(start), e = formatTime(end);
	QFontMetrics fm(f);
	double sw = fm.horizontalAdvance(s), ew = fm.horizontalAdvance(e);
	double sx = std::max(labels.left(), std::min(xs - sw / 2, labels.right() - sw - ew - 8));
	double ex = std::min(labels.right() - ew, std::max(xe - ew / 2, sx + sw + 8));
	painter.drawText(QRectF(sx, labels.top(), sw + 2, labels.height()), Qt::AlignLeft | Qt::AlignVCenter, s);
	painter.drawText(QRectF(ex, labels.top(), ew + 2, labels.height()), Qt::AlignLeft | Qt::AlignVCenter, e);
	QString len = QString(L("length %1")).arg(formatTime(end - start));
	double lw = fm.horizontalAdvance(len);
	double mid = (xs + xe) / 2 - lw / 2;
	if (mid > sx + sw + 8 && mid + lw < ex - 8)
	{
		painter.setPen(QColor(201, 191, 255));
		painter.drawText(QRectF(mid, labels.top(), lw + 2, labels.height()), Qt::AlignLeft | Qt::AlignVCenter, len);
	}
}


void SoundView::resizeEvent(QResizeEvent* evt)
{
	Q_UNUSED(evt)
	// Invalidate drawings
	m_drawnBins = 0;
}


void SoundView::setSound(const SoundInfo& sound)
{
	bool filenameDiffers = m_soundInfo.filename != sound.filename;
	m_soundInfo = sound;
	if (filenameDiffers)
		m_drawnBins = 0;
	if (filenameDiffers && !sound.filename.isEmpty())
	{
		SampleVisualizerThread::GetInstance().startAnalysis(sound.filename.toUtf8(), kBins);
		m_timer->start(250);
	}
	else
	{
		update();
	}
}


void SoundView::setPlayhead(double seconds)
{
	m_playhead = seconds;
	update();
}


void SoundView::onTimer()
{
	SampleVisualizerThread& t = SampleVisualizerThread::GetInstance();
	if (t.getBinsProcessed() >= (size_t)kBins || !t.isRunning())
		m_timer->setInterval(1000); // done (or as good as): no need to repaint that often
	update();
}


SoundView::Handle SoundView::handleAt(const QPoint& pos) const
{
	double start, end;
	currentCrop(&start, &end);
	double ds = std::abs(pos.x() - xAt(start));
	double de = std::abs(pos.x() - xAt(end));
	if (std::min(ds, de) > kGrab)
		return NoHandle;
	return ds <= de ? StartHandle : EndHandle;
}


void SoundView::mousePressEvent(QMouseEvent* evt)
{
	if (evt->button() != Qt::LeftButton)
		return;
	double start, end;
	currentCrop(&start, &end);
	m_dragStart = start;
	m_dragEnd = end;
	Handle h = handleAt(evt->pos());
	if (h == NoHandle)
	{
		// click somewhere: move the closer marker there
		double t = timeAt(evt->pos().x());
		h = std::abs(t - start) <= std::abs(t - end) ? StartHandle : EndHandle;
	}
	m_drag = h;
	mouseMoveEvent(evt);
}


void SoundView::mouseMoveEvent(QMouseEvent* evt)
{
	if (m_drag == NoHandle)
	{
		setCursor(handleAt(evt->pos()) != NoHandle ? Qt::SizeHorCursor : Qt::PointingHandCursor);
		return;
	}
	const double minLen = 0.05;
	double t = timeAt(evt->pos().x());
	if (m_drag == StartHandle)
		m_dragStart = std::min(t, m_dragEnd - minLen);
	else
		m_dragEnd = std::max(t, m_dragStart + minLen);
	m_dragStart = std::max(0.0, m_dragStart);
	m_dragEnd = std::min(songLength(), m_dragEnd);
	update();
}


void SoundView::mouseReleaseEvent(QMouseEvent* evt)
{
	Q_UNUSED(evt)
	if (m_drag == NoHandle)
		return;
	m_drag = NoHandle;
	emit cropDragged(m_dragStart, m_dragEnd);
	update();
}


void SoundView::drawWaves(QPainter* painter)
{
	preparePaths();

	painter->drawPath(m_path[0]);
	painter->drawPath(m_path[1]);
}


void SoundView::preparePaths()
{
	SampleVisualizerThread& t = SampleVisualizerThread::GetInstance();
	size_t bins = std::min(t.getBinsProcessed(), (size_t)kBins);
	if (m_drawnBins < bins)
	{
		QRectF r = waveRect();
		double fhh = r.height() * 0.5;
		double top = r.top();
		double fw = r.width();
		double fbins = (double)bins;
		double shortScale = 1.0 / ((double)std::numeric_limits<short>::max() * 1.1);
		m_path[0] = QPainterPath(QPointF(r.left(), top + fhh));
		m_path[1] = QPainterPath(QPointF(r.left(), top + fhh));
		for (size_t i = 0; i < bins; ++i)
		{
			double binValue0 = (double)t.getBins()[i * 2] * shortScale;
			double binValue1 = (double)t.getBins()[i * 2 + 1] * shortScale;
			double x = r.left() + (double)i * (1.0 / kBins) * fw;
			m_path[0].lineTo(x, top + (1.0 + binValue0) * fhh);
			m_path[1].lineTo(x, top + (1.0 + binValue1) * fhh);
		}
		double endx = r.left() + fw * fbins * (1.0 / kBins);
		m_path[0].lineTo(endx, top + fhh);
		m_path[1].lineTo(endx, top + fhh);
		m_path[0].closeSubpath();
		m_path[1].closeSubpath();
		m_drawnBins = bins;
	}
}
