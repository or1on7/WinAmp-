#include "MediaProbe.hpp"

#include <QByteArray>
#include <QFile>

#include <memory>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavcodec/codec_par.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/dict.h>
#include <libavutil/error.h>
#include <libavutil/mathematics.h>
}

namespace {

struct FormatContextDeleter
{
    void operator()(AVFormatContext *context) const noexcept
    {
        if (context != nullptr) {
            avformat_close_input(&context);
        }
    }
};

using FormatContextPtr = std::unique_ptr<AVFormatContext, FormatContextDeleter>;

QString ffmpegError(int errorCode)
{
    char buffer[AV_ERROR_MAX_STRING_SIZE] = {};
    if (av_strerror(errorCode, buffer, sizeof(buffer)) == 0) {
        return QString::fromUtf8(buffer);
    }

    return QStringLiteral("Erreur FFmpeg %1").arg(errorCode);
}

QString metadataValue(const AVDictionary *metadata, const char *key)
{
    if (metadata == nullptr) {
        return {};
    }

    const AVDictionaryEntry *entry = av_dict_get(metadata, key, nullptr, 0);
    if (entry == nullptr || entry->value == nullptr) {
        return {};
    }

    return QString::fromUtf8(entry->value);
}

void setMetadata(const AVDictionary *containerMetadata,
                 const AVDictionary *streamMetadata,
                 const char *key,
                 QString &destination)
{
    destination = metadataValue(containerMetadata, key);
    if (destination.isEmpty()) {
        destination = metadataValue(streamMetadata, key);
    }
}

} // namespace

MediaInfo MediaProbe::probe(const QString &filePath)
{
    MediaInfo info;
    info.filePath = filePath;

    if (filePath.isEmpty()) {
        info.error = QStringLiteral("Le chemin du fichier est vide.");
        return info;
    }

    const QByteArray encodedPath = QFile::encodeName(filePath);
    if (encodedPath.isEmpty() || encodedPath.contains('\0')) {
        info.error = QStringLiteral("Le chemin du fichier est invalide.");
        return info;
    }

    AVFormatContext *rawContext = nullptr;
    const int openResult = avformat_open_input(
        &rawContext, encodedPath.constData(), nullptr, nullptr);
    FormatContextPtr formatContext(rawContext);

    if (openResult < 0) {
        info.error = QStringLiteral("Impossible d'ouvrir le fichier : %1")
                         .arg(ffmpegError(openResult));
        return info;
    }
    if (!formatContext) {
        info.error = QStringLiteral("Impossible d'ouvrir le fichier : contexte FFmpeg absent.");
        return info;
    }

    const int streamInfoResult = avformat_find_stream_info(formatContext.get(), nullptr);
    if (streamInfoResult < 0) {
        info.error = QStringLiteral("Impossible de lire les informations des flux : %1")
                         .arg(ffmpegError(streamInfoResult));
        return info;
    }

    const int audioStreamIndex = av_find_best_stream(
        formatContext.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (audioStreamIndex < 0) {
        info.error = QStringLiteral("Aucun flux audio exploitable : %1")
                         .arg(ffmpegError(audioStreamIndex));
        return info;
    }
    if (static_cast<unsigned int>(audioStreamIndex) >= formatContext->nb_streams) {
        info.error = QStringLiteral("Le flux audio sélectionné est invalide.");
        return info;
    }

    AVStream *audioStream = formatContext->streams[audioStreamIndex];
    if (audioStream == nullptr || audioStream->codecpar == nullptr) {
        info.error = QStringLiteral("Les paramètres du flux audio sont absents.");
        return info;
    }

    const AVCodecParameters *audioParameters = audioStream->codecpar;
    setMetadata(formatContext->metadata, audioStream->metadata, "title", info.title);
    setMetadata(formatContext->metadata, audioStream->metadata, "artist", info.artist);
    setMetadata(formatContext->metadata, audioStream->metadata, "album", info.album);

    if (formatContext->iformat != nullptr && formatContext->iformat->name != nullptr) {
        info.formatName = QString::fromUtf8(formatContext->iformat->name);
    }

    if (formatContext->duration != AV_NOPTS_VALUE && formatContext->duration > 0) {
        info.durationMs = av_rescale_q(formatContext->duration,
                                       AVRational{1, AV_TIME_BASE},
                                       AVRational{1, 1000});
    } else if (audioStream->duration != AV_NOPTS_VALUE && audioStream->duration > 0
               && audioStream->time_base.num > 0 && audioStream->time_base.den > 0) {
        info.durationMs = av_rescale_q(audioStream->duration,
                                       audioStream->time_base,
                                       AVRational{1, 1000});
    }

    if (formatContext->bit_rate > 0) {
        info.bitRate = formatContext->bit_rate;
    } else if (audioParameters->bit_rate > 0) {
        info.bitRate = audioParameters->bit_rate;
    }

    if (audioParameters->sample_rate > 0) {
        info.sampleRate = audioParameters->sample_rate;
    }
    if (audioParameters->ch_layout.nb_channels > 0) {
        info.channels = audioParameters->ch_layout.nb_channels;
    }

    info.valid = true;
    return info;
}
