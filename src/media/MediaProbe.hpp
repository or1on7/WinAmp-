#pragma once

#include <QMetaType>
#include <QString>
#include <QtGlobal>

struct MediaInfo
{
    bool valid = false;
    QString filePath;
    QString title;
    QString artist;
    QString album;
    QString formatName;
    QString error;
    qint64 durationMs = 0;
    int sampleRate = 0;
    int channels = 0;
    qint64 bitRate = 0;
};

Q_DECLARE_METATYPE(MediaInfo)

class MediaProbe
{
public:
    static MediaInfo probe(const QString &filePath);
};
