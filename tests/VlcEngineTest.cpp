#include "playback/VlcEngine.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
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
    QFile logFile(QCoreApplication::applicationDirPath() + QStringLiteral("/clearMedia-steps.log"));
    QVERIFY(logFile.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate));
    QTextStream log(&logFile);
    const auto checkpoint = [&log](const QString &message) {
        log << message << '\n';
        log.flush();
    };

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString mediaPath = directory.filePath(QStringLiteral("track.wav"));
    QFile mediaFile(mediaPath);
    QVERIFY(mediaFile.open(QIODevice::WriteOnly));
    mediaFile.close();
    const QUrl source = QUrl::fromLocalFile(mediaPath);

    VlcEngine engine;
    checkpoint(QStringLiteral("isValid=") + QString::number(engine.isValid()));
    QVERIFY2(engine.isValid(), qPrintable(engine.initializationError()));

    const bool sourceSet = engine.setMedia(source);
    checkpoint(QStringLiteral("setMedia source=") + QString::number(sourceSet));
    QVERIFY(sourceSet);
    checkpoint(QStringLiteral("hasMedia=") + QString::number(engine.hasMedia()));
    QVERIFY(engine.hasMedia());

    // Un échec de remplacement conserve le média précédent.
    const bool invalidSet = engine.setMedia(QUrl());
    checkpoint(QStringLiteral("setMedia invalid=") + QString::number(invalidSet)
               + QStringLiteral(" hasMedia=") + QString::number(engine.hasMedia()));
    QVERIFY(!invalidSet);
    QVERIFY(engine.hasMedia());

    checkpoint(QStringLiteral("before clearMedia"));
    engine.clearMedia();
    checkpoint(QStringLiteral("after clearMedia hasMedia=") + QString::number(engine.hasMedia())
               + QStringLiteral(" state=") + QString::number(static_cast<int>(engine.state())));
    QVERIFY(!engine.hasMedia());
    QVERIFY(engine.state() == VlcEngine::State::Idle);
    QCOMPARE(engine.timeMs(), static_cast<qint64>(0));
    QCOMPARE(engine.durationMs(), static_cast<qint64>(0));

    checkpoint(QStringLiteral("before play"));
    engine.play();
    checkpoint(QStringLiteral("after play hasMedia=") + QString::number(engine.hasMedia())
               + QStringLiteral(" state=") + QString::number(static_cast<int>(engine.state())));
    QVERIFY(!engine.hasMedia());
    QVERIFY(engine.state() == VlcEngine::State::Idle);
    checkpoint(QStringLiteral("done"));
}

QTEST_GUILESS_MAIN(VlcEngineTest)

#include "VlcEngineTest.moc"
