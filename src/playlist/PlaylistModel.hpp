#pragma once

#include <QAbstractTableModel>
#include <QString>
#include <QUrl>
#include <QVector>

#include <optional>

struct PlaylistTrack {
    QUrl source;
    QString filePath;
    QString title;
    QString artist;
    QString album;
    qint64 durationMs = 0;
    int sampleRate = 0;
    int channels = 0;
};

class PlaylistModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    enum Column {
        TitleColumn,
        ArtistColumn,
        DurationColumn,
        ColumnCount
    };

    enum Role {
        SourceRole = Qt::UserRole + 1,
        FilePathRole
    };

    explicit PlaylistModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool removeRows(int row, int count,
                    const QModelIndex &parent = QModelIndex()) override;

    int addTrack(const PlaylistTrack &track);
    void updateTrack(int row, const PlaylistTrack &track);
    std::optional<PlaylistTrack> trackAt(int row) const;
    int count() const;
    void clear();

private:
    QVector<PlaylistTrack> m_tracks;
};
