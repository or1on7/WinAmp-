#include "playback/VlcEngine.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class VlcEngineTest : public QObject
{
    Q_OBJECT

private slots:
    void defaults();
    void equalizerLimits();
    void clearMedia();
};

void VlcEngineTest::defaults()
{
    VlcEngine engine;
    QVERIFY2(engine.isValid(), qPrintable(engine.initializationError()));
    QVERIFY(engine.state() == VlcEngine::State::Idle);
    QVERIFY(!engine.hasMedia());
    QCOMPARE(engine.timeMs(), static_cast<qint64>(0));
    QCOMPARE(engine.durationMs(), static_cast<qint64>(0));
    QCOMPARE(VlcEngine::bandCount(), 10);
    QCOMPARE(VlcEngine::bandFrequency(0), 60.0);
    QCOMPARE(VlcEngine::bandFrequency(9), 16000.0);
    QCOMPARE(VlcEngine::bandFrequency(-1), 0.0);
    QVERIFY(!engine.setMedia(QUrl()));
}

void VlcEngineTest::equalizerLimits()
{
    VlcEngine engine;
    QVERIFY2(engine.isValid(), qPrintable(engine.initializationError()));

    engine.setPreamp(42.0);
    QCOMPARE(engine.preamp(), 20.0);
    engine.setPreamp(-42.0);
    QCOMPARE(engine.preamp(), -20.0);
    engine.setBandGain(0, 42.0);
    QCOMPARE(engine.bandGain(0), 20.0);
    engine.setBandGain(0, -42.0);
    QCOMPARE(engine.bandGain(0), -20.0);
    engine.setBandGain(-1, 10.0);
    engine.setBandGain(VlcEngine::bandCount(), 10.0);
    QCOMPARE(engine.bandGain(-1), 0.0);
    QCOMPARE(engine.bandGain(VlcEngine::bandCount()), 0.0);
}

void VlcEngineTest::clearMedia()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString mediaPath = directory.filePath(QStringLiteral("track.wav"));
    QFile mediaFile(mediaPath);
    QVERIFY(mediaFile.open(QIODevice::WriteOnly));
    mediaFile.close();
    const QUrl source = QUrl::fromLocalFile(mediaPath);

    VlcEngine engine;
    QVERIFY2(engine.isValid(), qPrintable(engine.initializationError()));
    QVERIFY(engine.setMedia(source));
    QVERIFY(engine.hasMedia());

    // Un échec de remplacement conserve le média précédent.
    QVERIFY(!engine.setMedia(QUrl()));
    QVERIFY(engine.hasMedia());

    engine.clearMedia();
    QVERIFY(!engine.hasMedia());
    QVERIFY(engine.state() == VlcEngine::State::Idle);
    QCOMPARE(engine.timeMs(), static_cast<qint64>(0));
    QCOMPARE(engine.durationMs(), static_cast<qint64>(0));

    engine.play();
    QVERIFY(!engine.hasMedia());
    QVERIFY(engine.state() == VlcEngine::State::Idle);
}

QTEST_GUILESS_MAIN(VlcEngineTest)

#include "VlcEngineTest.moc"
