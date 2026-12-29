#include "media/YoutubeResolver.hpp"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

bool writeFile(const QString &path, const QByteArray &content, bool executable = false)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    if (file.write(content) != content.size()) {
        return false;
    }
    file.close();
    if (executable) {
        return QFile::setPermissions(path,
                                     QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                         | QFileDevice::ExeOwner | QFileDevice::ReadGroup
                                         | QFileDevice::ExeGroup | QFileDevice::ReadOther
                                         | QFileDevice::ExeOther);
    }
    return true;
}

QString fakeProgramPath(const QTemporaryDir &directory, const QString &baseName)
{
#ifdef Q_OS_WIN
    return directory.filePath(baseName + QStringLiteral(".bat"));
#else
    return directory.filePath(baseName + QStringLiteral(".sh"));
#endif
}

QByteArray fakeScript(const QByteArray &output)
{
#ifdef Q_OS_WIN
    return QByteArray("@echo off\r\necho ") + output + "\r\n";
#else
    return QByteArray("#!/bin/sh\nprintf '%s\\n' '") + output + "'\n";
#endif
}

} // namespace

class YoutubeResolverTest : public QObject
{
    Q_OBJECT

private slots:
    void resolvesJson();
    void rejectsInvalidJson();
    void requiresCookie();
    void checksYoutubeHosts();
};

void YoutubeResolverTest::resolvesJson()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString cookie = directory.filePath(QStringLiteral("cookie session.txt"));
    const QString program = fakeProgramPath(directory, QStringLiteral("fake yt-dlp"));
    QVERIFY(writeFile(cookie, "fake-cookie"));
    QVERIFY(writeFile(program,
                      fakeScript("{\"url\":\"https://example.com/audio.m4a\","
                                 "\"title\":\"Test title\",\"uploader\":\"Test artist\",\"duration\":12.5}"),
                      true));

    const QUrl source(QStringLiteral("https://www.youtube.com/watch?v=abc"));
    const YoutubeResolveResult result = YoutubeResolver::resolve(source, cookie, program);
    QVERIFY2(result.success, qPrintable(result.error));
    QCOMPARE(result.originalUrl, source);
    QCOMPARE(result.streamUrl, QUrl(QStringLiteral("https://example.com/audio.m4a")));
    QCOMPARE(result.title, QStringLiteral("Test title"));
    QCOMPARE(result.artist, QStringLiteral("Test artist"));
    QCOMPARE(result.durationMs, static_cast<qint64>(12500));
}

void YoutubeResolverTest::rejectsInvalidJson()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString cookie = directory.filePath(QStringLiteral("cookies.txt"));
    const QString program = fakeProgramPath(directory, QStringLiteral("fake-yt-dlp"));
    QVERIFY(writeFile(cookie, "fake-cookie"));
    QVERIFY(writeFile(program, fakeScript("not-json"), true));

    const YoutubeResolveResult result = YoutubeResolver::resolve(
        QUrl(QStringLiteral("https://youtu.be/abc")), cookie, program);
    QVERIFY(!result.success);
    QVERIFY(!result.error.isEmpty());
}

void YoutubeResolverTest::requiresCookie()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const YoutubeResolveResult result = YoutubeResolver::resolve(
        QUrl(QStringLiteral("https://youtu.be/abc")),
        directory.filePath(QStringLiteral("missing.txt")), QStringLiteral("yt-dlp"));
    QVERIFY(!result.success);
    QVERIFY(result.error.contains(QStringLiteral("cookies"), Qt::CaseInsensitive));
}

void YoutubeResolverTest::checksYoutubeHosts()
{
    QVERIFY(YoutubeResolver::isYouTubeUrl(QUrl(QStringLiteral("https://youtube.com/watch?v=abc"))));
    QVERIFY(YoutubeResolver::isYouTubeUrl(QUrl(QStringLiteral("https://www.youtube.com/watch?v=abc"))));
    QVERIFY(YoutubeResolver::isYouTubeUrl(QUrl(QStringLiteral("https://youtu.be/abc"))));
    QVERIFY(!YoutubeResolver::isYouTubeUrl(QUrl(QStringLiteral("https://youtube.com.evil.example/abc"))));
    QVERIFY(!YoutubeResolver::isYouTubeUrl(QUrl(QStringLiteral("https://vimeo.com/abc"))));
    QVERIFY(!YoutubeResolver::isYouTubeUrl(QUrl::fromLocalFile(QStringLiteral("/tmp/abc"))));
}

QTEST_GUILESS_MAIN(YoutubeResolverTest)

#include "YoutubeResolverTest.moc"
