#pragma once

#include <QMetaType>
#include <QString>
#include <QUrl>
#include <QtGlobal>

struct YoutubeResolveResult
{
    QUrl originalUrl;
    QUrl streamUrl;
    QString title;
    QString artist;
    QString error;
    qint64 durationMs = 0;
    bool success = false;
};

Q_DECLARE_METATYPE(YoutubeResolveResult)

class YoutubeResolver
{
public:
    static bool isYouTubeUrl(const QUrl &url);
    static YoutubeResolveResult resolve(const QUrl &source,
                                        const QString &cookieFile,
                                        const QString &binaryFile = QString());
};
