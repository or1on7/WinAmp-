#include "media/YoutubeResolver.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>

namespace {

QUrl streamUrlFromInfo(const QJsonObject &info)
{
    QString url = info.value(QStringLiteral("url")).toString();
    if (url.isEmpty()) {
        const QJsonArray downloads = info.value(QStringLiteral("requested_downloads")).toArray();
        for (const QJsonValue &value : downloads) {
            url = value.toObject().value(QStringLiteral("url")).toString();
            if (!url.isEmpty()) {
                break;
            }
        }
    }
    if (url.isEmpty()) {
        const QJsonArray formats = info.value(QStringLiteral("requested_formats")).toArray();
        for (const QJsonValue &value : formats) {
            const QJsonObject format = value.toObject();
            if (format.value(QStringLiteral("acodec")).toString() != QStringLiteral("none")
                && format.value(QStringLiteral("vcodec")).toString() == QStringLiteral("none")) {
                url = format.value(QStringLiteral("url")).toString();
                if (!url.isEmpty()) {
                    break;
                }
            }
        }
    }
    return QUrl(url);
}

} // namespace

bool YoutubeResolver::isYouTubeUrl(const QUrl &url)
{
    if (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https")) {
        return false;
    }
    const QString host = url.host().toLower();
    return host == QStringLiteral("youtube.com")
           || host.endsWith(QStringLiteral(".youtube.com"))
           || host == QStringLiteral("youtu.be");
}

YoutubeResolveResult YoutubeResolver::resolve(const QUrl &source,
                                              const QString &cookieFile,
                                              const QString &binaryFile)
{
    YoutubeResolveResult result;
    result.originalUrl = source;

    if (!isYouTubeUrl(source)) {
        result.error = QStringLiteral("URL YouTube invalide.");
        return result;
    }

    const QFileInfo cookieInfo(cookieFile);
    if (cookieFile.isEmpty() || !cookieInfo.isFile() || !cookieInfo.isReadable()) {
        result.error = QStringLiteral("Fichier de cookies YouTube absent ou illisible.");
        return result;
    }

    QString program = binaryFile.isEmpty() ? QStringLiteral("yt-dlp") : binaryFile;
    if (!program.contains(QLatin1Char('/'))) {
        program = QStandardPaths::findExecutable(program);
    }
    if (program.isEmpty() || !QFileInfo::exists(program)) {
        result.error = QStringLiteral("Exécutable yt-dlp introuvable.");
        return result;
    }

    QProcess process;
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    const QString binaryDirectory = QFileInfo(program).absolutePath();
    environment.insert(QStringLiteral("PATH"),
                       binaryDirectory + QLatin1Char(':') + environment.value(QStringLiteral("PATH")));
    process.setProcessEnvironment(environment);
    process.setProgram(program);
    process.setArguments({
        QStringLiteral("--ignore-config"),
        QStringLiteral("--no-warnings"),
        QStringLiteral("--no-cache-dir"),
        QStringLiteral("--no-playlist"),
        QStringLiteral("--cookies"), cookieFile,
        QStringLiteral("--format"), QStringLiteral("bestaudio[ext=m4a]/bestaudio"),
        QStringLiteral("--dump-single-json"),
        source.toString(),
    });
    process.start();
    if (!process.waitForStarted(10000)) {
        result.error = QStringLiteral("Impossible de démarrer yt-dlp.");
        return result;
    }
    process.closeWriteChannel();

    if (!process.waitForFinished(45000)) {
        process.kill();
        process.waitForFinished(2000);
        result.error = QStringLiteral("Délai dépassé pendant la résolution YouTube.");
        return result;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        result.error = QStringLiteral("yt-dlp a échoué avec le code %1.").arg(process.exitCode());
        return result;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(process.readAllStandardOutput(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        result.error = QStringLiteral("Réponse yt-dlp invalide.");
        return result;
    }

    const QJsonObject info = document.object();
    result.streamUrl = streamUrlFromInfo(info);
    result.title = info.value(QStringLiteral("title")).toString();
    result.artist = info.value(QStringLiteral("uploader")).toString();
    if (result.artist.isEmpty()) {
        result.artist = info.value(QStringLiteral("channel")).toString();
    }
    const double duration = info.value(QStringLiteral("duration")).toDouble(-1.0);
    if (duration > 0.0) {
        result.durationMs = static_cast<qint64>(duration * 1000.0 + 0.5);
    }

    if (!result.streamUrl.isValid()
        || (result.streamUrl.scheme() != QStringLiteral("http")
            && result.streamUrl.scheme() != QStringLiteral("https"))) {
        result.error = QStringLiteral("Aucun flux audio exploitable dans la réponse yt-dlp.");
        return result;
    }

    result.success = true;
    return result;
}
