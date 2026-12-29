#include "util/TimeFormat.hpp"

#include <QtTest>

class TimeFormatTest : public QObject
{
    Q_OBJECT

private slots:
    void minutesAndSeconds();
    void hoursMinutesAndSeconds();
    void negativeDuration();
};

void TimeFormatTest::minutesAndSeconds()
{
    QCOMPARE(TimeFormat::toString(0), QStringLiteral("--:--"));
    QCOMPARE(TimeFormat::toString(1000), QStringLiteral("00:01"));
    QCOMPARE(TimeFormat::toString(61000), QStringLiteral("01:01"));
    QCOMPARE(TimeFormat::toString(599000), QStringLiteral("09:59"));
}

void TimeFormatTest::hoursMinutesAndSeconds()
{
    QCOMPARE(TimeFormat::toString(3600000), QStringLiteral("1:00:00"));
    QCOMPARE(TimeFormat::toString(3661000), QStringLiteral("1:01:01"));
    QCOMPARE(TimeFormat::toString(36000000), QStringLiteral("10:00:00"));
}

void TimeFormatTest::negativeDuration()
{
    QCOMPARE(TimeFormat::toString(-1), QStringLiteral("--:--"));
    QCOMPARE(TimeFormat::toString(-61000), QStringLiteral("--:--"));
}

QTEST_GUILESS_MAIN(TimeFormatTest)

#include "TimeFormatTest.moc"
