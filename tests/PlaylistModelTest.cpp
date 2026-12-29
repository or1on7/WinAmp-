#include "playlist/PlaylistModel.hpp"

#include <QSignalSpy>
#include <QtTest>

namespace {
PlaylistTrack makeTrack(const QString &title, qint64 durationMs = 61000)
{
    PlaylistTrack track;
    track.source = QUrl::fromLocalFile(QStringLiteral("/tmp/") + title + QStringLiteral(".ogg"));
    track.filePath = QStringLiteral("/tmp/") + title + QStringLiteral(".ogg");
    track.title = title;
    track.artist = QStringLiteral("Artiste de ") + title;
    track.album = QStringLiteral("Album de ") + title;
    track.durationMs = durationMs;
    track.sampleRate = 44100;
    track.channels = 2;
    return track;
}
}

class PlaylistModelTest : public QObject
{
    Q_OBJECT

private slots:
    void addTrack();
    void readTrack();
    void updateTrack();
    void removeRows();
    void limitsAndClear();
};

void PlaylistModelTest::addTrack()
{
    PlaylistModel model;
    QSignalSpy insertedSpy(&model, &QAbstractItemModel::rowsInserted);
    const PlaylistTrack track = makeTrack(QStringLiteral("Premier"));

    QCOMPARE(model.addTrack(track), 0);
    QCOMPARE(model.addTrack(makeTrack(QStringLiteral("Second"))), 1);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.columnCount(), PlaylistModel::ColumnCount);
    QCOMPARE(insertedSpy.count(), 2);

    const std::optional<PlaylistTrack> stored = model.trackAt(0);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->source, track.source);
    QCOMPARE(stored->filePath, track.filePath);
    QCOMPARE(stored->title, track.title);
    QCOMPARE(stored->artist, track.artist);
    QCOMPARE(stored->album, track.album);
    QCOMPARE(stored->durationMs, track.durationMs);
    QCOMPARE(stored->sampleRate, track.sampleRate);
    QCOMPARE(stored->channels, track.channels);
}

void PlaylistModelTest::readTrack()
{
    PlaylistModel model;
    const PlaylistTrack track = makeTrack(QStringLiteral("Lecture"), 61000);
    model.addTrack(track);

    const QModelIndex titleIndex = model.index(0, PlaylistModel::TitleColumn);
    const QModelIndex artistIndex = model.index(0, PlaylistModel::ArtistColumn);
    const QModelIndex durationIndex = model.index(0, PlaylistModel::DurationColumn);

    QCOMPARE(model.data(titleIndex).toString(), track.title);
    QCOMPARE(model.data(artistIndex).toString(), track.artist);
    QCOMPARE(model.data(durationIndex).toString(), QStringLiteral("01:01"));
    QCOMPARE(model.data(titleIndex, PlaylistModel::SourceRole).toUrl(), track.source);
    QCOMPARE(model.data(titleIndex, PlaylistModel::FilePathRole).toString(), track.filePath);
    QCOMPARE(model.data(titleIndex, Qt::ToolTipRole).toString(), track.filePath);
    QCOMPARE(model.data(durationIndex, Qt::TextAlignmentRole).toInt(),
             static_cast<int>(Qt::AlignRight | Qt::AlignVCenter));
    QVERIFY(!model.flags(titleIndex).testFlag(Qt::ItemIsEditable));

    QCOMPARE(model.headerData(PlaylistModel::TitleColumn, Qt::Horizontal).toString(),
             QStringLiteral("Titre"));
    QCOMPARE(model.headerData(PlaylistModel::ArtistColumn, Qt::Horizontal).toString(),
             QStringLiteral("Artiste"));
    QCOMPARE(model.headerData(PlaylistModel::DurationColumn, Qt::Horizontal).toString(),
             QStringLiteral("Durée"));
}

void PlaylistModelTest::updateTrack()
{
    PlaylistModel model;
    model.addTrack(makeTrack(QStringLiteral("Avant")));
    QSignalSpy changedSpy(&model, &QAbstractItemModel::dataChanged);
    const PlaylistTrack updated = makeTrack(QStringLiteral("Après"), 3661000);

    model.updateTrack(0, updated);

    QCOMPARE(changedSpy.count(), 1);
    QCOMPARE(model.count(), 1);
    QVERIFY(model.trackAt(0).has_value());
    QCOMPARE(model.trackAt(0)->title, updated.title);
    QCOMPARE(model.trackAt(0)->durationMs, updated.durationMs);
    QCOMPARE(model.data(model.index(0, PlaylistModel::TitleColumn)).toString(), updated.title);
    QCOMPARE(model.data(model.index(0, PlaylistModel::ArtistColumn)).toString(), updated.artist);
    QCOMPARE(model.data(model.index(0, PlaylistModel::DurationColumn)).toString(),
             QStringLiteral("1:01:01"));
}

void PlaylistModelTest::removeRows()
{
    PlaylistModel model;
    model.addTrack(makeTrack(QStringLiteral("Un")));
    model.addTrack(makeTrack(QStringLiteral("Deux")));
    model.addTrack(makeTrack(QStringLiteral("Trois")));
    QSignalSpy removedSpy(&model, &QAbstractItemModel::rowsRemoved);

    QVERIFY(model.removeRows(1, 1));

    QCOMPARE(removedSpy.count(), 1);
    QCOMPARE(model.count(), 2);
    QCOMPARE(model.trackAt(0)->title, QStringLiteral("Un"));
    QCOMPARE(model.trackAt(1)->title, QStringLiteral("Trois"));
}

void PlaylistModelTest::limitsAndClear()
{
    PlaylistModel model;
    QSignalSpy changedSpy(&model, &QAbstractItemModel::dataChanged);
    QSignalSpy removedSpy(&model, &QAbstractItemModel::rowsRemoved);
    QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);

    QVERIFY(!model.trackAt(-1).has_value());
    QVERIFY(!model.trackAt(0).has_value());
    QVERIFY(!model.data(QModelIndex()).isValid());
    QVERIFY(!model.removeRows(0, 1));
    QVERIFY(!model.removeRows(-1, 1));
    model.updateTrack(0, makeTrack(QStringLiteral("Invalide")));
    QCOMPARE(changedSpy.count(), 0);

    model.addTrack(makeTrack(QStringLiteral("Unique")));
    QVERIFY(!model.trackAt(1).has_value());
    QVERIFY(!model.removeRows(0, 0));
    QVERIFY(!model.removeRows(0, 2));
    QVERIFY(!model.removeRows(1, 1));
    QVERIFY(!model.removeRows(0, 1, model.index(0, 0)));
    QCOMPARE(removedSpy.count(), 0);
    QCOMPARE(model.count(), 1);

    model.clear();
    QCOMPARE(resetSpy.count(), 1);
    QCOMPARE(model.count(), 0);
    QCOMPARE(model.rowCount(), 0);
    QVERIFY(!model.trackAt(0).has_value());

    model.clear();
    QCOMPARE(resetSpy.count(), 1);
}

QTEST_GUILESS_MAIN(PlaylistModelTest)

#include "PlaylistModelTest.moc"
