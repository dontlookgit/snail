#include "Models.h"
#include "TrackTableModel.h"

#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QtTest>

#include <cmath>

class SnailModelTests : public QObject {
    Q_OBJECT
private slots:
    void durationFormatting();
    void trackJsonRoundTrip();
    void formatSummaryUsesActualValues();
    void formatSummaryNeverInventsMissingFields();
    void playerStateParsing();
    void qualityOfferParsing();
    void trackTableModelBasics();
    void trackTableModelHighlightsCurrentTrack();
};

void SnailModelTests::durationFormatting()
{
    QCOMPARE(snail::formatDuration(0), QStringLiteral("0:00"));
    QCOMPARE(snail::formatDuration(65'000), QStringLiteral("1:05"));
    QCOMPARE(snail::formatDuration(245'000), QStringLiteral("4:05"));
    QCOMPARE(snail::formatDuration(-5), QStringLiteral("0:00"));
}

void SnailModelTests::trackJsonRoundTrip()
{
    QJsonObject src{
        {QStringLiteral("id"), QStringLiteral("3135556")},
        {QStringLiteral("title"), QStringLiteral("Harder, Better, Faster, Stronger")},
        {QStringLiteral("artist"), QStringLiteral("Daft Punk")},
        {QStringLiteral("album"), QStringLiteral("Discovery")},
        {QStringLiteral("artworkUrl"), QStringLiteral("https://cdn-images.dzcdn.net/cover.jpg")},
        {QStringLiteral("durationMs"), 224000},
        {QStringLiteral("explicit"), false},
        {QStringLiteral("trackNumber"), 4},
    };
    const snail::Track t = snail::Track::fromJson(src);
    QCOMPARE(t.id, QStringLiteral("3135556"));
    QCOMPARE(t.title, QStringLiteral("Harder, Better, Faster, Stronger"));
    QCOMPARE(t.artist, QStringLiteral("Daft Punk"));
    QCOMPARE(t.album, QStringLiteral("Discovery"));
    QCOMPARE(t.durationMs, 224000);
    QCOMPARE(t.trackNumber, 4);
    QCOMPARE(t.durationText(), QStringLiteral("3:44"));

    const snail::Track again = snail::Track::fromJson(t.toJson());
    QCOMPARE(again.id, t.id);
    QCOMPARE(again.title, t.title);
    QCOMPARE(again.durationMs, t.durationMs);
    QCOMPARE(again.artworkUrl, t.artworkUrl);
}

void SnailModelTests::formatSummaryUsesActualValues()
{
    const QString json = QStringLiteral(
        R"({"rawFormat":"FLAC","codec":"flac","lossless":true,"sampleRate":44100,"bitDepth":16,)"
        R"("channels":2,"bitrateKbps":904,"preview":false,"outputRate":44100,"outputBitDepth":16,"outputChannels":2})");
    const snail::FormatInfo f = snail::FormatInfo::fromJson(QJsonDocument::fromJson(json.toUtf8()).object());
    QCOMPARE(f.summary(), QStringLiteral("FLAC · 16-bit / 44.1 kHz · 904 kbps"));
}

void SnailModelTests::formatSummaryNeverInventsMissingFields()
{
    const QString json = QStringLiteral(
        R"({"rawFormat":"MP3_320","codec":"mp3","lossless":false,"sampleRate":0,"bitDepth":0,"bitrateKbps":0})");
    const snail::FormatInfo f = snail::FormatInfo::fromJson(QJsonDocument::fromJson(json.toUtf8()).object());
    // Raw quality names never substitute for measured values: with no actual
    // bitrate/sample rate the line stays simply "MP3".
    QCOMPARE(f.summary(), QStringLiteral("MP3"));

    const QString mp3 = QStringLiteral(
        R"({"rawFormat":"MP3_320","codec":"mp3","lossless":false,"sampleRate":44100,"bitDepth":0,"bitrateKbps":320})");
    QCOMPARE(snail::FormatInfo::fromJson(QJsonDocument::fromJson(mp3.toUtf8()).object()).summary(),
             QStringLiteral("MP3 · 44.1 kHz · 320 kbps"));

    const snail::FormatInfo empty;
    QVERIFY(empty.summary().isEmpty());
}

void SnailModelTests::playerStateParsing()
{
    const QString json = QStringLiteral(
        R"({"state":"playing","positionMs":125000,"durationMs":245000,)"
        R"("track":{"id":"42","title":"After Dark","artist":"Mr.Kitty","album":"Time","durationMs":245000},)"
        R"("index":0,"queueLength":3,"hasNext":true,"hasPrevious":false,"shuffle":true,"repeat":"all",)"
        R"("volume":0.8,"format":{"rawFormat":"FLAC","codec":"flac","lossless":true,"sampleRate":44100,"bitDepth":16,"bitrateKbps":904},)"
        R"("qualityRequested":"lossless","gapless":true,"spectrumEnabled":true})");
    const snail::PlayerState s = snail::PlayerState::fromJson(QJsonDocument::fromJson(json.toUtf8()).object());
    QVERIFY(s.isPlaying());
    QVERIFY(s.track.has_value());
    QCOMPARE(s.track->title, QStringLiteral("After Dark"));
    QVERIFY(s.format.has_value());
    QVERIFY(s.format->lossless);
    QCOMPARE(s.format->bitrateKbps, 904);
    QCOMPARE(s.repeat, QStringLiteral("all"));
    QVERIFY(s.shuffle);
    QVERIFY(s.spectrumEnabled);
    QVERIFY(s.errorCode.isEmpty());
}

void SnailModelTests::qualityOfferParsing()
{
    const QString json = QStringLiteral(
        R"({"trackId":"7","requested":"lossless","resolved":{"rawFormat":"MP3_320","codec":"mp3","lossless":false,)"
        R"("sampleRate":44100,"bitDepth":16,"bitrateKbps":320},"reason":"lower_quality",)"
        R"("canPlayOnce":true,"canPlayPreview":false,"queueIndex":2})");
    const snail::QualityOffer offer = snail::QualityOffer::fromJson(QJsonDocument::fromJson(json.toUtf8()).object());
    QCOMPARE(offer.trackId, QStringLiteral("7"));
    QCOMPARE(offer.reason, QStringLiteral("lower_quality"));
    QVERIFY(offer.canPlayOnce);
    QVERIFY(!offer.canPlayPreview);
    QCOMPARE(offer.queueIndex, 2);
    QVERIFY(!offer.resolved.lossless);
}

void SnailModelTests::trackTableModelBasics()
{
    TrackTableModel model;
    QCOMPARE(model.rowCount(), 0);
    QCOMPARE(model.columnCount(), static_cast<int>(TrackTableModel::ColumnCount));

    snail::Track a;
    a.id = QStringLiteral("a");
    a.title = QStringLiteral("Alpha");
    a.artist = QStringLiteral("Artist A");
    a.album = QStringLiteral("Album");
    a.durationMs = 61000;
    snail::Track b;
    b.id = QStringLiteral("b");
    b.title = QStringLiteral("Beta");
    b.artist = QStringLiteral("Artist B");
    b.durationMs = 122000;
    model.setTracks({a, b});

    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0, TrackTableModel::TitleColumn)).toString(), QStringLiteral("Alpha"));
    QCOMPARE(model.data(model.index(1, TrackTableModel::DurationColumn)).toString(), QStringLiteral("2:02"));
    QCOMPARE(model.data(model.index(0, TrackTableModel::NumberColumn)).toInt(), 1);
    QCOMPARE(model.data(model.index(0, TrackTableModel::FormatColumn)).toString(), QStringLiteral("—"));
    QCOMPARE(model.headerData(TrackTableModel::ArtistColumn, Qt::Horizontal).toString(), QStringLiteral("Artist"));
    QVERIFY(model.trackAt(1) != nullptr);
    QCOMPARE(model.trackAt(1)->id, QStringLiteral("b"));
    QVERIFY(model.trackAt(2) == nullptr);
}

void SnailModelTests::trackTableModelHighlightsCurrentTrack()
{
    TrackTableModel model;
    snail::Track a;
    a.id = QStringLiteral("a");
    a.title = QStringLiteral("Alpha");
    snail::Track b;
    b.id = QStringLiteral("b");
    b.title = QStringLiteral("Beta");
    model.setTracks({a, b});
    model.setPlayingTrack(QStringLiteral("b"), true);

    const QModelIndex titleA = model.index(0, TrackTableModel::TitleColumn);
    const QModelIndex titleB = model.index(1, TrackTableModel::TitleColumn);
    QVERIFY(model.data(titleA, Qt::BackgroundRole).isNull());
    // Current row uses a muted purple gradient rather than a flat fill.
    const QBrush selectedBrush = model.data(titleB, Qt::BackgroundRole).value<QBrush>();
    QCOMPARE(selectedBrush.style(), Qt::LinearGradientPattern);
    const QGradientStops stops = selectedBrush.gradient()->stops();
    QVERIFY(!stops.isEmpty());
    QCOMPARE(stops.first().second, QColor(QStringLiteral("#5B4A70")));
    QCOMPARE(stops.last().second, QColor(QStringLiteral("#3C2F50")));
    QCOMPARE(model.data(titleB, Qt::ForegroundRole).value<QColor>(), QColor(QStringLiteral("#FFFFFF")));
    QCOMPARE(model.data(titleB, Qt::FontRole).value<QFont>().weight(), QFont::Weight(600));
    QVERIFY(!model.data(titleA, Qt::FontRole).isValid());
    // The current row's number is replaced by the equalizer-bars icon.
    QVERIFY(!model.data(model.index(1, TrackTableModel::NumberColumn), Qt::DisplayRole).isValid());
    QVERIFY(model.data(model.index(1, TrackTableModel::NumberColumn), Qt::DecorationRole).isValid());
    QCOMPARE(model.data(model.index(0, TrackTableModel::NumberColumn), Qt::DisplayRole).toInt(), 1);

    model.setTrackFormat(QStringLiteral("b"), QStringLiteral("FLAC"));
    QCOMPARE(model.data(model.index(1, TrackTableModel::FormatColumn), Qt::DisplayRole).toString(),
             QStringLiteral("FLAC"));
}

QTEST_GUILESS_MAIN(SnailModelTests)
#include "test_models.moc"
