#include "Models.h"

#include <QJsonValue>
#include <QStringList>

namespace snail {

namespace {

QString str(const QJsonObject &o, QLatin1String key)
{
    return o.value(key).toString();
}

qint64 i64(const QJsonObject &o, QLatin1String key)
{
    return static_cast<qint64>(o.value(key).toDouble());
}

int integer(const QJsonObject &o, QLatin1String key)
{
    return o.value(key).toInt();
}

bool boolean(const QJsonObject &o, QLatin1String key)
{
    return o.value(key).toBool();
}

} // namespace

QString formatDuration(qint64 ms)
{
    if (ms < 0) {
        ms = 0;
    }
    const qint64 totalSeconds = ms / 1000;
    const qint64 minutes = totalSeconds / 60;
    const qint64 seconds = totalSeconds % 60;
    return QStringLiteral("%1:%2").arg(minutes).arg(seconds, 2, 10, QLatin1Char('0'));
}

Track Track::fromJson(const QJsonObject &obj)
{
    Track t;
    t.id = str(obj, QLatin1String("id"));
    t.title = str(obj, QLatin1String("title"));
    t.artist = str(obj, QLatin1String("artist"));
    t.album = str(obj, QLatin1String("album"));
    t.artworkUrl = str(obj, QLatin1String("artworkUrl"));
    t.durationMs = i64(obj, QLatin1String("durationMs"));
    t.explicitContent = boolean(obj, QLatin1String("explicit"));
    t.trackNumber = integer(obj, QLatin1String("trackNumber"));
    return t;
}

QJsonObject Track::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("title"), title);
    o.insert(QStringLiteral("artist"), artist);
    o.insert(QStringLiteral("album"), album);
    o.insert(QStringLiteral("artworkUrl"), artworkUrl);
    o.insert(QStringLiteral("durationMs"), static_cast<double>(durationMs));
    o.insert(QStringLiteral("explicit"), explicitContent);
    o.insert(QStringLiteral("trackNumber"), trackNumber);
    return o;
}

QString Track::durationText() const
{
    return formatDuration(durationMs);
}

Playlist Playlist::fromJson(const QJsonObject &obj)
{
    Playlist p;
    p.id = str(obj, QLatin1String("id"));
    p.name = str(obj, QLatin1String("name"));
    p.owner = str(obj, QLatin1String("owner"));
    p.trackCount = integer(obj, QLatin1String("trackCount"));
    p.artworkUrl = str(obj, QLatin1String("artworkUrl"));
    return p;
}

Album Album::fromJson(const QJsonObject &obj)
{
    Album a;
    a.id = str(obj, QLatin1String("id"));
    a.name = str(obj, QLatin1String("name"));
    a.artist = str(obj, QLatin1String("artist"));
    a.artworkUrl = str(obj, QLatin1String("artworkUrl"));
    return a;
}

ArtistInfo ArtistInfo::fromJson(const QJsonObject &obj)
{
    ArtistInfo a;
    a.id = str(obj, QLatin1String("id"));
    a.name = str(obj, QLatin1String("name"));
    a.artworkUrl = str(obj, QLatin1String("artworkUrl"));
    return a;
}

QVector<Track> tracksFromArray(const QJsonArray &array)
{
    QVector<Track> tracks;
    tracks.reserve(array.size());
    for (const QJsonValue &v : array) {
        if (v.isObject()) {
            tracks.push_back(Track::fromJson(v.toObject()));
        }
    }
    return tracks;
}

SearchResults SearchResults::fromJson(const QJsonObject &obj)
{
    SearchResults r;
    r.tracks = tracksFromArray(obj.value(QLatin1String("tracks")).toArray());
    for (const QJsonValue &v : obj.value(QLatin1String("albums")).toArray()) {
        r.albums.push_back(Album::fromJson(v.toObject()));
    }
    for (const QJsonValue &v : obj.value(QLatin1String("artists")).toArray()) {
        r.artists.push_back(ArtistInfo::fromJson(v.toObject()));
    }
    for (const QJsonValue &v : obj.value(QLatin1String("playlists")).toArray()) {
        r.playlists.push_back(Playlist::fromJson(v.toObject()));
    }
    return r;
}

Account Account::fromJson(const QJsonObject &obj)
{
    Account a;
    a.name = str(obj, QLatin1String("name"));
    a.offer = str(obj, QLatin1String("offer"));
    a.canHighQuality = boolean(obj, QLatin1String("canHq"));
    a.canHiFi = boolean(obj, QLatin1String("canHifi"));
    a.premium = boolean(obj, QLatin1String("premium"));
    a.loggedIn = boolean(obj, QLatin1String("loggedIn"));
    return a;
}

QString Account::planLabel() const
{
    if (canHiFi) {
        return QStringLiteral("HiFi · Lossless");
    }
    if (canHighQuality) {
        return QStringLiteral("Premium · MP3 320");
    }
    if (premium) {
        return QStringLiteral("Premium");
    }
    return QStringLiteral("Deezer Free");
}

FormatInfo FormatInfo::fromJson(const QJsonObject &obj)
{
    FormatInfo f;
    f.rawFormat = str(obj, QLatin1String("rawFormat"));
    f.codec = str(obj, QLatin1String("codec"));
    f.lossless = boolean(obj, QLatin1String("lossless"));
    f.sampleRate = integer(obj, QLatin1String("sampleRate"));
    f.bitDepth = integer(obj, QLatin1String("bitDepth"));
    f.channels = integer(obj, QLatin1String("channels"));
    f.bitrateKbps = integer(obj, QLatin1String("bitrateKbps"));
    f.preview = boolean(obj, QLatin1String("preview"));
    f.outputRate = integer(obj, QLatin1String("outputRate"));
    f.outputBitDepth = integer(obj, QLatin1String("outputBitDepth"));
    f.outputChannels = integer(obj, QLatin1String("outputChannels"));
    return f;
}

QString FormatInfo::summary() const
{
    // Confirmed reference format line:
    //   FLAC · 16-bit / 44.1 kHz · 904 kbps
    // Missing actual values are omitted, never guessed from the quality label.
    QString head;
    if (lossless) {
        head = QStringLiteral("FLAC");
    } else if (rawFormat.contains(QStringLiteral("MP3")) || codec.compare(QStringLiteral("mp3"), Qt::CaseInsensitive) == 0) {
        head = QStringLiteral("MP3");
    } else if (!codec.isEmpty()) {
        head = codec.toUpper();
    }
    if (head.isEmpty()) {
        return QString();
    }

    QStringList parts;
    parts.push_back(head);

    QString depthAndRate;
    if (lossless && bitDepth > 0) {
        depthAndRate = QStringLiteral("%1-bit").arg(bitDepth);
    }
    if (sampleRate > 0) {
        const QString rate = sampleRate % 1000 == 0
                                 ? QStringLiteral("%1 kHz").arg(sampleRate / 1000)
                                 : QStringLiteral("%1 kHz").arg(static_cast<double>(sampleRate) / 1000.0, 0, 'f', 1);
        if (!depthAndRate.isEmpty()) {
            depthAndRate += QStringLiteral(" / ");
        }
        depthAndRate += rate;
    }
    if (!depthAndRate.isEmpty()) {
        parts.push_back(depthAndRate);
    }
    if (bitrateKbps > 0) {
        parts.push_back(QStringLiteral("%1 kbps").arg(bitrateKbps));
    }
    if (preview) {
        parts.push_back(QStringLiteral("30-second preview"));
    }
    return parts.join(QStringLiteral(" · "));
}

PlayerState PlayerState::fromJson(const QJsonObject &obj)
{
    PlayerState s;
    s.state = str(obj, QLatin1String("state"));
    if (s.state.isEmpty()) {
        s.state = QStringLiteral("stopped");
    }
    s.positionMs = i64(obj, QLatin1String("positionMs"));
    s.durationMs = i64(obj, QLatin1String("durationMs"));
    const QJsonValue trackVal = obj.value(QLatin1String("track"));
    if (trackVal.isObject()) {
        s.track = Track::fromJson(trackVal.toObject());
    }
    s.index = integer(obj, QLatin1String("index"));
    s.queueLength = integer(obj, QLatin1String("queueLength"));
    s.hasNext = boolean(obj, QLatin1String("hasNext"));
    s.hasPrevious = boolean(obj, QLatin1String("hasPrevious"));
    s.shuffle = boolean(obj, QLatin1String("shuffle"));
    s.repeat = str(obj, QLatin1String("repeat"));
    s.volume = obj.value(QLatin1String("volume")).toDouble(1.0);
    const QJsonValue formatVal = obj.value(QLatin1String("format"));
    if (formatVal.isObject()) {
        s.format = FormatInfo::fromJson(formatVal.toObject());
    }
    s.qualityRequested = str(obj, QLatin1String("qualityRequested"));
    s.error = str(obj, QLatin1String("error"));
    s.errorCode = str(obj, QLatin1String("errorCode"));
    s.gapless = boolean(obj, QLatin1String("gapless"));
    s.replayGain = boolean(obj, QLatin1String("replayGain"));
    s.crossfadeMs = integer(obj, QLatin1String("crossfadeMs"));
    s.spectrumEnabled = boolean(obj, QLatin1String("spectrumEnabled"));
    s.outputDeviceId = str(obj, QLatin1String("outputDeviceId"));
    return s;
}

QualityOffer QualityOffer::fromJson(const QJsonObject &obj)
{
    QualityOffer q;
    q.trackId = str(obj, QLatin1String("trackId"));
    q.requested = str(obj, QLatin1String("requested"));
    q.resolved = FormatInfo::fromJson(obj.value(QLatin1String("resolved")).toObject());
    q.reason = str(obj, QLatin1String("reason"));
    q.canPlayOnce = boolean(obj, QLatin1String("canPlayOnce"));
    q.canPlayPreview = boolean(obj, QLatin1String("canPlayPreview"));
    q.queueIndex = integer(obj, QLatin1String("queueIndex"));
    return q;
}

} // namespace snail
