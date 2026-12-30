#pragma once

#include "Models.h"

#include <QAbstractTableModel>
#include <QStringList>

class TrackTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column {
        NumberColumn = 0,
        TitleColumn,
        ArtistColumn,
        AlbumColumn,
        DurationColumn,
        FormatColumn,
        ColumnCount
    };

    explicit TrackTableModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    void setTracks(QVector<snail::Track> tracks, const QString &defaultFormat = QStringLiteral("—"));
    const QVector<snail::Track> &tracks() const { return m_tracks; }
    const snail::Track *trackAt(int row) const;
    QString trackFormat(int row) const;

    void setPlayingTrack(const QString &trackId, bool playing);
    QString playingTrackId() const { return m_playingTrackId; }
    int currentRow() const;
    void setTrackFormat(const QString &trackId, const QString &format);

private:
    QVector<snail::Track> m_tracks;
    QVector<QString> m_formats;
    QString m_playingTrackId;
};
