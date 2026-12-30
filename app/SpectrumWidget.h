#pragma once

#include "DesignTokens.h"

#include <QJsonArray>
#include <QTimer>
#include <QVector>
#include <QWidget>

// Real-time audio spectrum bars. Live data comes from the engine's PCM tap and
// FFT analyser. In signed-out demo mode a static placeholder profile is shown;
// it does not animate and is never presented as live audio.
class SpectrumWidget : public QWidget {
    Q_OBJECT
public:
    explicit SpectrumWidget(QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void setBins(const QJsonArray &bins);
    void setDemoProfile();
    void setActive(bool active);
    void clearBins();

protected:
    void paintEvent(QPaintEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void animate();
    void setTarget(const QVector<float> &bins, bool immediate);

    static constexpr int kBarCount = Tokens::Metric::kSpectrumBarCount;
    QVector<float> m_target;
    QVector<float> m_level;
    QTimer m_timer;
    bool m_active = false;
};
