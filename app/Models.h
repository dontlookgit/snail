#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <optional>

namespace snail {

struct Artist {
    QString id;
    QString name;
};

struct Track {
    QString id;
    QString title;
    QString artist;
    QString album;
    QString artworkUrl;
    qint64 durationMs = 0;
    bool explicitContent = false;
    int trackNumber = 0;

    static Track fromJson(const QJsonObject &obj);
    QJsonObject toJson() const;
    QString durationText() const;
};

struct Playlist {
    QString id;
    QString name;
    QString owner;
    int trackCount = 0;
    QString artworkUrl;

    static Playlist fromJson(const QJsonObject &obj);
};

struct Album {
    QString id;
    QString name;
    QString artist;
    QString artworkUrl;

    static Album fromJson(const QJsonObject &obj);
};

struct ArtistInfo {
    QString id;
    QString name;
    QString artworkUrl;

    static ArtistInfo fromJson(const QJsonObject &obj);
};

struct SearchResults {
    QVector<Track> tracks;
    QVector<Album> albums;
    QVector<ArtistInfo> artists;
    QVector<Playlist> playlists;

    static SearchResults fromJson(const QJsonObject &obj);
};

struct Account {
    QString name;
    QString offer;
    bool canHighQuality = false;
    bool canHiFi = false;
    bool premium = false;
    bool loggedIn = false;

    static Account fromJson(const QJsonObject &obj);
    QString planLabel() const;
};

struct FormatInfo {
    QString rawFormat;
    QString codec;
    bool lossless = false;
    int sampleRate = 0;
    int bitDepth = 0;
    int channels = 0;
    int bitrateKbps = 0;
    bool preview = false;
    int outputRate = 0;
    int outputBitDepth = 0;
    int outputChannels = 0;

    static FormatInfo fromJson(const QJsonObject &obj);
    QString summary() const;
};

struct PlayerState {
    QString state = QStringLiteral("stopped");
    qint64 positionMs = 0;
    qint64 durationMs = 0;
    std::optional<Track> track;
    int index = -1;
    int queueLength = 0;
    bool hasNext = false;
    bool hasPrevious = false;
    bool shuffle = false;
    QString repeat = QStringLiteral("off");
    double volume = 1.0;
    std::optional<FormatInfo> format;
    QString qualityRequested;
    QString error;
    QString errorCode;
    bool gapless = true;
    bool replayGain = false;
    int crossfadeMs = 0;
    bool spectrumEnabled = false;
    QString outputDeviceId;

    static PlayerState fromJson(const QJsonObject &obj);
    bool isPlaying() const { return state == QStringLiteral("playing"); }
    bool isPaused() const { return state == QStringLiteral("paused"); }
    bool isActive() const { return isPlaying() || state == QStringLiteral("loading") || isPaused(); }
};

struct QualityOffer {
    QString trackId;
    QString requested;
    FormatInfo resolved;
    QString reason;
    bool canPlayOnce = false;
    bool canPlayPreview = false;
    int queueIndex = -1;

    static QualityOffer fromJson(const QJsonObject &obj);
};

QString formatDuration(qint64 ms);
QVector<Track> tracksFromArray(const QJsonArray &array);

} // namespace snail

Q_DECLARE_METATYPE(snail::Account)
