#include "playlist/PlaylistModel.hpp"

#include "util/TimeFormat.hpp"

PlaylistModel::PlaylistModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

int PlaylistModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_tracks.size());
}

int PlaylistModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= count()
        || index.column() < 0 || index.column() >= ColumnCount) {
        return {};
    }

    const PlaylistTrack &track = m_tracks.at(index.row());

    switch (role) {
    case Qt::DisplayRole:
        switch (index.column()) {
        case TitleColumn:
            return track.title;
        case ArtistColumn:
            return track.artist;
        case DurationColumn:
            return TimeFormat::toString(track.durationMs);
        default:
            return {};
        }
    case Qt::TextAlignmentRole:
        if (index.column() == DurationColumn) {
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        }
        break;
    case Qt::ToolTipRole:
        return track.filePath;
    case SourceRole:
        return track.source;
    case FilePathRole:
        return track.filePath;
    default:
        break;
    }

    return {};
}

QVariant PlaylistModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }

    switch (section) {
    case TitleColumn:
        return tr("Titre");
    case ArtistColumn:
        return tr("Artiste");
    case DurationColumn:
        return tr("Durée");
    default:
        return {};
    }
}

Qt::ItemFlags PlaylistModel::flags(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return Qt::NoItemFlags;
    }

    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

bool PlaylistModel::removeRows(int row, int count, const QModelIndex &parent)
{
    const int trackCount = static_cast<int>(m_tracks.size());
    if (parent.isValid() || row < 0 || count <= 0 || row >= trackCount
        || count > trackCount - row) {
        return false;
    }

    beginRemoveRows(parent, row, row + count - 1);
    m_tracks.erase(m_tracks.begin() + row, m_tracks.begin() + row + count);
    endRemoveRows();
    return true;
}

int PlaylistModel::addTrack(const PlaylistTrack &track)
{
    const int row = static_cast<int>(m_tracks.size());
    beginInsertRows(QModelIndex(), row, row);
    m_tracks.append(track);
    endInsertRows();
    return row;
}

void PlaylistModel::updateTrack(int row, const PlaylistTrack &track)
{
    if (row < 0 || row >= count()) {
        return;
    }

    m_tracks[row] = track;
    emit dataChanged(index(row, TitleColumn), index(row, DurationColumn),
                     {Qt::DisplayRole, Qt::TextAlignmentRole, Qt::ToolTipRole,
                      SourceRole, FilePathRole});
}

std::optional<PlaylistTrack> PlaylistModel::trackAt(int row) const
{
    if (row < 0 || row >= count()) {
        return std::nullopt;
    }

    return m_tracks.at(row);
}

int PlaylistModel::count() const
{
    return static_cast<int>(m_tracks.size());
}

void PlaylistModel::clear()
{
    if (m_tracks.isEmpty()) {
        return;
    }

    beginResetModel();
    m_tracks.clear();
    endResetModel();
}
