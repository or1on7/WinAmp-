#include "media/MediaProbe.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

void append16(QByteArray &bytes, quint16 value)
{
    bytes.append(static_cast<char>(value & 0xffU));
    bytes.append(static_cast<char>((value >> 8U) & 0xffU));
}

void append32(QByteArray &bytes, quint32 value)
{
    bytes.append(static_cast<char>(value & 0xffU));
    bytes.append(static_cast<char>((value >> 8U) & 0xffU));
    bytes.append(static_cast<char>((value >> 16U) & 0xffU));
    bytes.append(static_cast<char>((value >> 24U) & 0xffU));
}

QByteArray makeOneSecondMonoWav()
{
    constexpr quint32 sampleRate = 8000;
    constexpr quint16 channelCount = 1;
    constexpr quint16 bitsPerSample = 16;
    constexpr quint32 dataSize = sampleRate * channelCount * (bitsPerSample / 8U);
    constexpr quint16 blockAlign = channelCount * (bitsPerSample / 8U);
    constexpr quint32 byteRate = sampleRate * blockAlign;

    QByteArray bytes;
    bytes.append("RIFF", 4);
    append32(bytes, 36U + dataSize);
    bytes.append("WAVE", 4);
    bytes.append("fmt ", 4);
    append32(bytes, 16U);
    append16(bytes, 1U);
    append16(bytes, channelCount);
    append32(bytes, sampleRate);
    append32(bytes, byteRate);
    append16(bytes, blockAlign);
    append16(bytes, bitsPerSample);
    bytes.append("data", 4);
    append32(bytes, dataSize);
    bytes.append(QByteArray(static_cast<qsizetype>(dataSize), '\0'));
    return bytes;
}

} // namespace

class MediaProbeTest : public QObject
{
    Q_OBJECT

private slots:
    void probeValidWav();
    void rejectInvalidData();
};

void MediaProbeTest::probeValidWav()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("sample.wav"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray wav = makeOneSecondMonoWav();
    QCOMPARE(file.write(wav), static_cast<qint64>(wav.size()));
    file.close();

    const MediaInfo info = MediaProbe::probe(path);
    QVERIFY2(info.valid, qPrintable(info.error));
    QCOMPARE(info.filePath, path);
    QCOMPARE(info.sampleRate, 8000);
    QCOMPARE(info.channels, 1);
    QVERIFY(info.durationMs >= 990 && info.durationMs <= 1010);
    QVERIFY(info.bitRate > 0);
    QVERIFY(!info.formatName.isEmpty());
}

void MediaProbeTest::rejectInvalidData()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("invalid.bin"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray invalidData = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
    QCOMPARE(file.write(invalidData), static_cast<qint64>(invalidData.size()));
    file.close();

    const MediaInfo info = MediaProbe::probe(path);
    QVERIFY(!info.valid);
    QVERIFY(!info.error.isEmpty());
}

QTEST_GUILESS_MAIN(MediaProbeTest)

#include "MediaProbeTest.moc"
