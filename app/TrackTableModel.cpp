#include "TrackTableModel.h"

#include "DesignTokens.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QIcon>
#include <QLinearGradient>

namespace {

bool isPlayingIdValid(const QString &id)
{
    return !id.isEmpty();
}

} // namespace

TrackTableModel::TrackTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int TrackTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_tracks.size());
}

int TrackTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

const snail::Track *TrackTableModel::trackAt(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_tracks.size())) {
        return nullptr;
    }
    return &m_tracks.at(row);
}

QString TrackTableModel::trackFormat(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_formats.size())) {
        return QStringLiteral("—");
    }
    return m_formats.at(row);
}

int TrackTableModel::currentRow() const
{
    if (!isPlayingIdValid(m_playingTrackId)) {
        return -1;
    }
    for (int row = 0; row < static_cast<int>(m_tracks.size()); ++row) {
        if (m_tracks.at(row).id == m_playingTrackId) {
            return row;
        }
    }
    return -1;
}

QVariant TrackTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_tracks.size())) {
        return QVariant();
    }
    const snail::Track &track = m_tracks.at(index.row());
    const bool isCurrent = index.row() == currentRow();

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case NumberColumn:
            // The current row's number is replaced by the equalizer-bars icon
            // via DecorationRole, matching the confirmed reference.
            return isCurrent ? QVariant() : QVariant(index.row() + 1);
        case TitleColumn:
            return track.title;
        case ArtistColumn:
            return track.artist;
        case AlbumColumn:
            return track.album;
        case DurationColumn:
            return track.durationText();
        case FormatColumn:
            return trackFormat(index.row());
        default:
            return QVariant();
        }
    }
    if (role == Qt::DecorationRole && index.column() == NumberColumn && isCurrent) {
        return QIcon(QStringLiteral(":/icons/equalizer-playing.svg"));
    }
    if (role == Qt::TextAlignmentRole) {
        if (index.column() == NumberColumn || index.column() == DurationColumn) {
            return static_cast<int>(Qt::AlignVCenter | Qt::AlignRight);
        }
        return static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft);
    }
    if (role == Qt::ToolTipRole) {
        return track.title + QStringLiteral(" — ") + track.artist;
    }
    if (role == Qt::FontRole && isCurrent) {
        QFont font;
        font.setWeight(static_cast<QFont::Weight>(Tokens::Font::kTableCurrentWeight));
        return font;
    }
    if (role == Qt::ForegroundRole) {
        const char *token = isCurrent ? Tokens::Color::kTextSelected : Tokens::Color::kTextTableBody;
        return QColor(QString::fromLatin1(token));
    }
    if (role == Qt::BackgroundRole && isCurrent) {
        // Muted purple gradient instead of a flat selection fill.
        QLinearGradient gradient(0.0, 0.0, 0.0, 1.0);
        gradient.setCoordinateMode(QGradient::ObjectBoundingMode);
        gradient.setColorAt(0.0, QColor(QString::fromLatin1(Tokens::Color::kSelectionTop)));
        gradient.setColorAt(0.55, QColor(QString::fromLatin1(Tokens::Color::kSelectionMid)));
        gradient.setColorAt(1.0, QColor(QString::fromLatin1(Tokens::Color::kSelection)));
        return QBrush(gradient);
    }
    return QVariant();
}

QVariant TrackTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QVariant();
    }
    switch (section) {
    case NumberColumn:
        return QStringLiteral("#");
    case TitleColumn:
        return QStringLiteral("Title");
    case ArtistColumn:
        return QStringLiteral("Artist");
    case AlbumColumn:
        return QStringLiteral("Album");
    case DurationColumn:
        return QStringLiteral("Duration");
    case FormatColumn:
        return QStringLiteral("Format");
    default:
        return QVariant();
    }
}

void TrackTableModel::setTracks(QVector<snail::Track> tracks, const QString &defaultFormat)
{
    beginResetModel();
    m_tracks = std::move(tracks);
    m_formats.clear();
    m_formats.reserve(m_tracks.size());
    for (int i = 0; i < static_cast<int>(m_tracks.size()); ++i) {
        m_formats.push_back(defaultFormat);
    }
    endResetModel();
}

void TrackTableModel::setPlayingTrack(const QString &trackId, bool playing)
{
    Q_UNUSED(playing)
    if (m_playingTrackId == trackId) {
        return;
    }
    m_playingTrackId = trackId;
    if (!m_tracks.isEmpty()) {
        emit dataChanged(index(0, 0), index(static_cast<int>(m_tracks.size()) - 1, ColumnCount - 1),
                         {Qt::DisplayRole, Qt::DecorationRole, Qt::BackgroundRole, Qt::ForegroundRole, Qt::FontRole});
    }
}

void TrackTableModel::setTrackFormat(const QString &trackId, const QString &format)
{
    for (int row = 0; row < static_cast<int>(m_tracks.size()); ++row) {
        if (m_tracks.at(row).id == trackId) {
            if (m_formats.at(row) == format) {
                return;
            }
            m_formats[row] = format;
            const QModelIndex idx = index(row, FormatColumn);
            emit dataChanged(idx, idx, {Qt::DisplayRole});
            return;
        }
    }
}
