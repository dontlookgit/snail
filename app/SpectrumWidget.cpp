#include "SpectrumWidget.h"

#include "DesignTokens.h"
#include "Theme.h"

#include <QHideEvent>
#include <QPainter>
#include <QShowEvent>

#include <algorithm>
#include <array>
#include <cmath>

namespace {

// Static placeholder spectrum used only while signed out (demo data). Its shape
// mirrors the confirmed reference capture; it is not driven by a timer.
constexpr std::array<float, Tokens::Metric::kSpectrumBarCount> kDemoProfile = {
    0.14F, 0.18F, 0.20F, 0.24F, 0.30F, 0.34F, 0.40F, 0.48F, 0.62F, 0.86F, 0.95F, 0.72F,
    0.58F, 0.69F, 0.56F, 0.52F, 0.64F, 0.55F, 0.60F, 0.66F, 0.51F, 0.47F, 0.39F, 0.35F,
    0.42F, 0.55F, 0.43F, 0.33F, 0.37F, 0.41F, 0.31F, 0.27F, 0.31F, 0.25F, 0.21F, 0.25F,
    0.19F, 0.16F, 0.15F, 0.13F, 0.105F, 0.085F, 0.075F, 0.065F, 0.058F, 0.052F, 0.047F, 0.043F,
};

} // namespace

SpectrumWidget::SpectrumWidget(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("spectrum"));
    setAccessibleName(tr("Audio spectrum analyser"));
    setFixedHeight(Tokens::Metric::kSpectrumHeight);
    setMinimumWidth(Tokens::Space::k48 * 4);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, &SpectrumWidget::animate);
    clearBins();
}

QSize SpectrumWidget::sizeHint() const
{
    return QSize(680, Tokens::Metric::kSpectrumHeight);
}

QSize SpectrumWidget::minimumSizeHint() const
{
    return QSize(240, Tokens::Metric::kSpectrumHeight);
}

void SpectrumWidget::clearBins()
{
    m_target.fill(0.0F, kBarCount);
    m_level.fill(0.0F, kBarCount);
    update();
}

void SpectrumWidget::setTarget(const QVector<float> &bins, bool immediate)
{
    if (bins.size() != kBarCount) {
        m_target.fill(0.0F, kBarCount);
        const int n = std::min(static_cast<int>(bins.size()), kBarCount);
        for (int i = 0; i < n; ++i) {
            m_target[i] = std::clamp(bins.at(i), 0.0F, 1.0F);
        }
    } else {
        m_target = bins;
    }
    if (immediate) {
        m_level = m_target;
        m_timer.stop();
    } else if (m_active && isVisible() && !m_timer.isActive()) {
        m_timer.start();
    }
    update();
}

void SpectrumWidget::setBins(const QJsonArray &bins)
{
    const int sourceCount = static_cast<int>(bins.size());
    if (sourceCount <= 0) {
        return;
    }
    QVector<float> mapped(kBarCount, 0.0F);
    for (int i = 0; i < kBarCount; ++i) {
        const int lo = (i * sourceCount) / kBarCount;
        int hi = ((i + 1) * sourceCount) / kBarCount;
        if (hi <= lo) {
            hi = lo + 1;
        }
        float peak = 0.0F;
        for (int j = lo; j < hi && j < sourceCount; ++j) {
            peak = std::max(peak, static_cast<float>(bins.at(j).toDouble()));
        }
        mapped[i] = std::clamp(peak, 0.0F, 1.0F);
    }
    setTarget(mapped, false);
}

void SpectrumWidget::setDemoProfile()
{
    QVector<float> demo(kBarCount);
    for (int i = 0; i < kBarCount; ++i) {
        demo[i] = kDemoProfile[static_cast<std::size_t>(i)];
    }
    setTarget(demo, true);
}

void SpectrumWidget::setActive(bool active)
{
    m_active = active;
    if (!active) {
        clearBins();
        m_timer.stop();
    } else if (isVisible() && !m_level.isEmpty()) {
        m_timer.start();
    }
    update();
}

void SpectrumWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_active) {
        m_timer.start();
    }
}

void SpectrumWidget::hideEvent(QHideEvent *event)
{
    m_timer.stop();
    QWidget::hideEvent(event);
}

void SpectrumWidget::animate()
{
    bool moving = false;
    for (int i = 0; i < m_level.size(); ++i) {
        const float target = i < m_target.size() ? m_target[i] : 0.0F;
        const float delta = target - m_level[i];
        if (delta > 0.0F) {
            m_level[i] += delta * 0.42F;
        } else {
            m_level[i] += delta * 0.14F;
        }
        if (std::abs(delta) > 0.001F) {
            moving = true;
        } else {
            m_level[i] = target;
        }
    }
    if (!moving && m_timer.isActive()) {
        m_timer.stop();
    }
    update();
}

void SpectrumWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setPen(Qt::NoPen);

    const int padH = Tokens::Metric::kSpectrumPadH;
    const int padV = Tokens::Metric::kSpectrumPadV;
    const qreal usableWidth = static_cast<qreal>(width() - 2 * padH);
    const qreal usableHeight = static_cast<qreal>(height() - 2 * padV);
    if (usableWidth <= 0.0 || usableHeight <= 0.0) {
        return;
    }
    const int count = static_cast<int>(m_level.size());
    if (count <= 0) {
        return;
    }
    const qreal slot = usableWidth / static_cast<qreal>(count);
    const qreal gap = std::min<qreal>(static_cast<qreal>(Tokens::Metric::kSpectrumBarGap), slot * 0.6);
    const qreal barWidth = std::max<qreal>(1.0, slot - gap);
    const qreal baseY = static_cast<qreal>(height() - padV);
    const qreal minH = static_cast<qreal>(Tokens::Metric::kSpectrumBarMinHeight);
    const QColor primary = Theme::color(Tokens::Color::kSpectrum);
    const QColor dim = Theme::color(Tokens::Color::kSpectrumDim);

    for (int i = 0; i < count; ++i) {
        const qreal level = static_cast<qreal>(std::clamp(m_level.at(i), 0.0F, 1.0F));
        const qreal barHeight = std::max<qreal>(minH, level * usableHeight);
        const qreal x = static_cast<qreal>(padH) + static_cast<qreal>(i) * slot + gap * 0.5;
        painter.setBrush(level < 0.20 ? dim : primary);
        painter.drawRect(QRectF(x, baseY - barHeight, barWidth, barHeight));
    }
}
