#include "MainWindow.h"

#include "DesignTokens.h"
#include "EngineClient.h"
#include "Theme.h"

#include <QAbstractButton>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QMetaObject>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

#include <cmath>
#include <memory>

namespace {

QString qualityDisplayName(const QString &level)
{
    if (level == QStringLiteral("lossless")) {
        return QStringLiteral("Lossless (HiFi)");
    }
    if (level == QStringLiteral("high")) {
        return QStringLiteral("High (MP3 320)");
    }
    if (level == QStringLiteral("normal")) {
        return QStringLiteral("Normal (MP3 128)");
    }
    return QStringLiteral("Best available");
}

} // namespace

void MainWindow::refreshEqState()
{
    if (!m_engine || !m_engine->isRunning()) {
        return;
    }
    const QPointer<MainWindow> self(this);
    m_engine->request(QStringLiteral("eq.get"), [this, self](const QJsonValue &result, const RpcError &error) {
        if (!self || error.failed) {
            return;
        }
        updateEqButton(result.toObject().value(QStringLiteral("enabled")).toBool());
    });
}

void MainWindow::handleQualityOffer(const QJsonObject &offerData)
{
    const snail::QualityOffer offer = snail::QualityOffer::fromJson(offerData);
    const QString resolved = offer.resolved.summary().isEmpty() ? offer.resolved.rawFormat : offer.resolved.summary();
    const QString requested = qualityDisplayName(offer.requested);

    QString text;
    if (offer.reason == QStringLiteral("preview_not_allowed")) {
        text = tr("Only a 30-second preview is available for this track.\n\n"
                  "Deezer returned: %1\nSnail did not start playback because previews are disabled by default.")
                   .arg(resolved);
    } else {
        text = tr("This track is not available at the requested quality.\n\n"
                  "Requested: %1\nDeezer returned: %2\n\n"
                  "Snail will never switch to a lower quality without asking.")
                   .arg(requested, resolved);
    }

    QMessageBox box(QMessageBox::Warning, tr("Quality unavailable"), text, QMessageBox::NoButton, this);
    QPushButton *playOnce = nullptr;
    QPushButton *playPreview = nullptr;
    QPushButton *changeQuality = nullptr;
    if (offer.canPlayOnce) {
        playOnce = box.addButton(tr("Play %1 once").arg(resolved), QMessageBox::AcceptRole);
    }
    if (offer.canPlayPreview) {
        playPreview = box.addButton(tr("Play preview once"), QMessageBox::AcceptRole);
    }
    changeQuality = box.addButton(tr("Change quality…"), QMessageBox::ActionRole);
    box.addButton(QMessageBox::Cancel);
    if (playOnce != nullptr) {
        box.setDefaultButton(playOnce);
    } else if (playPreview != nullptr) {
        box.setDefaultButton(playPreview);
    }
    box.exec();
    const QAbstractButton *clicked = box.clickedButton();
    if (clicked == nullptr) {
        return;
    }
    if (clicked == playOnce) {
        send(QStringLiteral("queue.jump"), QJsonObject{{QStringLiteral("index"), offer.queueIndex},
                                                         {QStringLiteral("allowLowerOnce"), true}});
    } else if (clicked == playPreview) {
        send(QStringLiteral("queue.jump"), QJsonObject{{QStringLiteral("index"), offer.queueIndex},
                                                         {QStringLiteral("allowPreviewOnce"), true}});
    } else if (clicked == changeQuality) {
        showSettingsDialog();
    }
}

void MainWindow::showSettingsDialog()
{
    using namespace Tokens;
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Settings — Snail"));
    dialog.setMinimumWidth(Metric::kDialogMinWidth);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(Space::k20, Space::k18, Space::k20, Space::k18);
    layout->setSpacing(Space::k12);

    auto *heading = new QLabel(tr("Settings"), &dialog);
    heading->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(heading);

    auto *form = new QFormLayout();
    form->setHorizontalSpacing(Space::k16);
    form->setVerticalSpacing(Space::k10);

    QSettings settings;
    auto *quality = new QComboBox(&dialog);
    quality->addItem(tr("Lossless (HiFi FLAC) — strict"), QStringLiteral("lossless"));
    quality->addItem(tr("High (MP3 320) — strict"), QStringLiteral("high"));
    quality->addItem(tr("Normal (MP3 128) — strict"), QStringLiteral("normal"));
    quality->addItem(tr("Best available — allow lower quality automatically"), QStringLiteral("best"));
    const QString savedLevel = settings.value(QStringLiteral("quality/level"), QStringLiteral("lossless")).toString();
    const int levelIndex = quality->findData(savedLevel);
    quality->setCurrentIndex(levelIndex >= 0 ? levelIndex : 0);
    form->addRow(tr("Streaming quality"), quality);

    auto *allowPreview = new QCheckBox(tr("Allow 30-second previews when no full track is available"), &dialog);
    allowPreview->setChecked(settings.value(QStringLiteral("quality/allowPreview"), false).toBool());
    form->addRow(QString(), allowPreview);

    auto *qualityHint = new QLabel(tr("Lossless is the default. Strict modes refuse a lower-quality stream and ask before playing it once. "
                                      "“Best available” explicitly permits automatic downgrades."), &dialog);
    qualityHint->setWordWrap(true);
    qualityHint->setObjectName(QStringLiteral("mutedLabel"));
    form->addRow(QString(), qualityHint);

    auto *gapless = new QCheckBox(tr("Gapless playback (preload the next track)"), &dialog);
    gapless->setChecked(settings.value(QStringLiteral("audio/gapless"), true).toBool());
    form->addRow(tr("Gapless"), gapless);

    auto *replayGain = new QCheckBox(tr("ReplayGain loudness normalization"), &dialog);
    replayGain->setChecked(settings.value(QStringLiteral("audio/replayGain"), false).toBool());
    form->addRow(tr("Loudness"), replayGain);

    auto *crossfade = new QSpinBox(&dialog);
    crossfade->setRange(0, 30);
    crossfade->setSuffix(tr(" s"));
    crossfade->setSpecialValueText(tr("Off"));
    crossfade->setValue(settings.value(QStringLiteral("audio/crossfadeMs"), 0).toInt() / 1000);
    form->addRow(tr("Crossfade (experimental)"), crossfade);

    auto *spectrum = new QCheckBox(tr("Show real-time spectrum analyser"), &dialog);
    spectrum->setChecked(settings.value(QStringLiteral("ui/spectrum"), true).toBool());
    form->addRow(tr("Visualizer"), spectrum);

    auto *device = new QComboBox(&dialog);
    device->addItem(tr("System default"), QString());
    if (m_engine && m_engine->isRunning()) {
        const QPointer<QComboBox> devicePtr(device);
        m_engine->request(QStringLiteral("audio.devices"), [devicePtr](const QJsonValue &result, const RpcError &) {
            if (!devicePtr) {
                return;
            }
            const QJsonObject obj = result.toObject();
            const QString current = obj.value(QStringLiteral("current")).toString();
            for (const QJsonValue &v : obj.value(QStringLiteral("devices")).toArray()) {
                const QJsonObject d = v.toObject();
                const QString id = d.value(QStringLiteral("id")).toString();
                if (!id.isEmpty()) {
                    devicePtr->addItem(d.value(QStringLiteral("name")).toString(), id);
                }
            }
            const int idx = devicePtr->findData(current);
            if (idx >= 0) {
                devicePtr->setCurrentIndex(idx);
            }
        });
    }
    form->addRow(tr("Audio output"), device);

    auto *transportNote = new QLabel(tr("Audio path in this version: shared output, 16-bit / 44.1 kHz. "
                                        "Exclusive and bit-perfect modes are not implemented yet."), &dialog);
    transportNote->setWordWrap(true);
    transportNote->setObjectName(QStringLiteral("mutedLabel"));
    form->addRow(QString(), transportNote);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&]() {
        const QString level = quality->currentData().toString();
        settings.setValue(QStringLiteral("quality/level"), level);
        settings.setValue(QStringLiteral("quality/allowPreview"), allowPreview->isChecked());
        settings.setValue(QStringLiteral("audio/gapless"), gapless->isChecked());
        settings.setValue(QStringLiteral("audio/replayGain"), replayGain->isChecked());
        settings.setValue(QStringLiteral("audio/crossfadeMs"), crossfade->value() * 1000);
        settings.setValue(QStringLiteral("ui/spectrum"), spectrum->isChecked());
        if (m_engine && m_engine->isRunning()) {
            m_engine->request(QStringLiteral("quality.set"),
                              QJsonObject{{QStringLiteral("level"), level}, {QStringLiteral("allowPreview"), allowPreview->isChecked()}});
            m_engine->request(QStringLiteral("settings.set"),
                              QJsonObject{{QStringLiteral("gapless"), gapless->isChecked()},
                                          {QStringLiteral("replayGain"), replayGain->isChecked()},
                                          {QStringLiteral("crossfadeMs"), crossfade->value() * 1000},
                                          {QStringLiteral("spectrumEnabled"), spectrum->isChecked()}});
            m_engine->request(QStringLiteral("audio.setDevice"), QJsonObject{{QStringLiteral("id"), device->currentData().toString()}});
        }
        dialog.accept();
    });
    layout->addWidget(buttons);
    dialog.exec();
}

void MainWindow::showEqualizerDialog()
{
    using namespace Tokens;
    if (!m_engine || !m_engine->isRunning()) {
        QMessageBox::warning(this, tr("Equalizer"), tr("The audio engine is not running."));
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(tr("Equalizer — Snail"));
    dialog.setMinimumWidth(Metric::kEqDialogWidth);
    auto *outer = new QVBoxLayout(&dialog);
    outer->setContentsMargins(Space::k20, Space::k18, Space::k20, Space::k18);
    outer->setSpacing(Space::k12);

    auto *heading = new QLabel(tr("Equalizer"), &dialog);
    heading->setObjectName(QStringLiteral("dialogTitle"));
    outer->addWidget(heading);

    auto *top = new QHBoxLayout();
    top->setSpacing(Space::k8);
    auto *enabled = new QCheckBox(tr("Enable equalizer"), &dialog);
    auto *presetLabel = new QLabel(tr("Preset"), &dialog);
    auto *preset = new QComboBox(&dialog);
    presetLabel->setBuddy(preset);
    top->addWidget(enabled);
    top->addStretch(1);
    top->addWidget(presetLabel);
    top->addWidget(preset);
    outer->addLayout(top);

    auto *bandsLayout = new QHBoxLayout();
    bandsLayout->setSpacing(Space::k12);
    const QStringList bandLabels = {QStringLiteral("31"), QStringLiteral("63"), QStringLiteral("125"),
                                    QStringLiteral("250"), QStringLiteral("500"), QStringLiteral("1k"),
                                    QStringLiteral("2k"), QStringLiteral("4k"), QStringLiteral("8k"),
                                    QStringLiteral("16k")};
    for (int i = 0; i < bandLabels.size(); ++i) {
        auto *column = new QVBoxLayout();
        column->setSpacing(Space::k4);
        auto *value = new QLabel(QStringLiteral("0.0"), &dialog);
        value->setObjectName(QStringLiteral("timeLabel"));
        value->setAlignment(Qt::AlignCenter);
        auto *slider = new QSlider(Qt::Vertical, &dialog);
        slider->setObjectName(QStringLiteral("eqBand"));
        slider->setProperty("bandIndex", i);
        slider->setRange(-120, 120);
        slider->setValue(0);
        slider->setMinimumHeight(Metric::kEqSliderHeight);
        slider->setTickInterval(30);
        slider->setTickPosition(QSlider::TicksBothSides);
        auto *freq = new QLabel(bandLabels.at(i), &dialog);
        freq->setObjectName(QStringLiteral("mutedLabel"));
        freq->setAlignment(Qt::AlignCenter);
        connect(slider, &QSlider::valueChanged, value, [value](int v) {
            value->setText(QStringLiteral("%1").arg(static_cast<double>(v) / 10.0, 0, 'f', 1));
        });
        column->addWidget(value);
        column->addWidget(slider, 1, Qt::AlignHCenter);
        column->addWidget(freq);
        bandsLayout->addLayout(column);
    }
    outer->addLayout(bandsLayout, 1);

    auto *hint = new QLabel(tr("10-band graphic EQ, ±12 dB. A future parametric EQ will expose frequency, Q and filter type per band."), &dialog);
    hint->setObjectName(QStringLiteral("mutedLabel"));
    hint->setWordWrap(true);
    outer->addWidget(hint);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close, &dialog);
    outer->addWidget(buttons);

    auto presetDirty = std::make_shared<bool>(false);
    auto loading = std::make_shared<bool>(false);
    const QPointer<QDialog> dialogPtr(&dialog);
    const QPointer<MainWindow> self(this);
    const QPointer<QComboBox> presetPtr(preset);
    const QPointer<QCheckBox> enabledPtr(enabled);

    auto applyGains = [dialogPtr, loading, presetDirty](const QJsonObject &eq) {
        if (!dialogPtr) {
            return;
        }
        *loading = true;
        const QJsonArray gains = eq.value(QStringLiteral("gains")).toArray();
        const QList<QSlider *> sliders = dialogPtr->findChildren<QSlider *>(QStringLiteral("eqBand"));
        for (QSlider *s : sliders) {
            const int idx = s->property("bandIndex").toInt();
            if (idx >= 0 && idx < gains.size()) {
                s->setValue(static_cast<int>(std::lround(gains.at(idx).toDouble() * 10.0)));
            }
        }
        *loading = false;
        *presetDirty = false;
    };

    m_engine->request(QStringLiteral("eq.get"), [self, dialogPtr, enabledPtr, presetPtr, applyGains](const QJsonValue &result, const RpcError &error) {
        if (!self || !dialogPtr || error.failed) {
            return;
        }
        const QJsonObject eq = result.toObject();
        if (enabledPtr) {
            const QSignalBlocker blocker(enabledPtr);
            enabledPtr->setChecked(eq.value(QStringLiteral("enabled")).toBool());
        }
        if (presetPtr) {
            const QSignalBlocker blocker(presetPtr);
            presetPtr->clear();
            for (const QJsonValue &v : eq.value(QStringLiteral("presetNames")).toArray()) {
                presetPtr->addItem(v.toString());
            }
            presetPtr->addItem(tr("Custom"));
            const int idx = presetPtr->findText(eq.value(QStringLiteral("preset")).toString());
            presetPtr->setCurrentIndex(idx >= 0 ? idx : 0);
        }
        applyGains(eq);
    });

    connect(preset, &QComboBox::activated, &dialog, [this, self, preset, loading, presetDirty](int) {
        if (*loading || !self) {
            return;
        }
        *presetDirty = false;
        const QString name = preset->currentText();
        if (name == tr("Custom") || name.isEmpty()) {
            return;
        }
        m_engine->request(QStringLiteral("eq.set"), QJsonObject{{QStringLiteral("preset"), name}},
                          [this, self](const QJsonValue &, const RpcError &error) {
                              if (self && error.failed) {
                                  reportRpcError(tr("Could not apply the equalizer preset"), error);
                              }
                          });
    });
    connect(enabled, &QCheckBox::toggled, &dialog, [this, self](bool on) {
        if (!self) {
            return;
        }
        m_engine->request(QStringLiteral("eq.set"), QJsonObject{{QStringLiteral("enabled"), on}},
                          [this, self](const QJsonValue &, const RpcError &error) {
                              if (self && error.failed) {
                                  reportRpcError(tr("Could not toggle the equalizer"), error);
                              }
                          });
    });

    for (QSlider *s : dialog.findChildren<QSlider *>(QStringLiteral("eqBand"))) {
        connect(s, &QSlider::sliderMoved, &dialog, [preset, presetDirty, loading]() {
            if (*loading) {
                return;
            }
            *presetDirty = true;
            const QSignalBlocker blocker(preset);
            preset->setCurrentIndex(preset->count() - 1);
        });
    }

    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, this, self, preset, enabled, presetDirty]() {
        QJsonArray gains;
        for (QSlider *s : dialog.findChildren<QSlider *>(QStringLiteral("eqBand"))) {
            gains.push_back(static_cast<double>(s->value()) / 10.0);
        }
        QJsonObject params{{QStringLiteral("enabled"), enabled->isChecked()}};
        if (!*presetDirty && preset->currentText() != tr("Custom")) {
            params.insert(QStringLiteral("preset"), preset->currentText());
        } else {
            params.insert(QStringLiteral("gains"), gains);
        }
        m_engine->request(QStringLiteral("eq.set"), params, [this, self](const QJsonValue &, const RpcError &error) {
            if (!self) {
                return;
            }
            if (error.failed) {
                reportRpcError(tr("Could not apply the equalizer"), error);
                return;
            }
            refreshEqState();
        });
    });

    dialog.exec();
    refreshEqState();
}

void MainWindow::showAbout()
{
    QMessageBox::about(this, tr("About Snail"),
                       tr("<h3>Snail 0.1.0</h3>"
                          "<p>A C++23 / Qt 6 Widgets frontend with a local Go audio engine built on the OpenDeezer SDK.</p>"
                          "<p>When no Deezer session is stored, the window shows the confirmed reference demo data. "
                          "Sign in from File → Log in with Deezer to use your own library.</p>"
                          "<p>Audio output in this version is shared-mode 16-bit / 44.1 kHz. "
                          "Exclusive output, bit-perfect playback and parametric EQ are not yet available.</p>"
                          "<p>Unofficial client — not affiliated with Deezer. Personal/educational use only. AGPL-3.0.</p>"));
}
