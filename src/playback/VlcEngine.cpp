#include "VlcEngine.hpp"

#include <QDir>
#include <QMetaObject>
#include <QMetaType>

#include <vlc/vlc.h>

#include <algorithm>
#include <cmath>

namespace {
constexpr libvlc_event_type_t ObservedEvents[] = {
    libvlc_MediaPlayerNothingSpecial,
    libvlc_MediaPlayerOpening,
    libvlc_MediaPlayerBuffering,
    libvlc_MediaPlayerPlaying,
    libvlc_MediaPlayerPaused,
    libvlc_MediaPlayerStopped,
    libvlc_MediaPlayerEndReached,
    libvlc_MediaPlayerEncounteredError,
};

double clampedPosition(double position)
{
    if (std::isnan(position)) {
        return 0.0;
    }
    return std::clamp(position, 0.0, 1.0);
}

double clampedGain(double gain)
{
    if (std::isnan(gain)) {
        return 0.0;
    }
    return std::clamp(gain, -20.0, 20.0);
}
} // namespace

VlcEngine::VlcEngine(QObject* parent)
    : QObject(parent)
{
    (void)qRegisterMetaType<VlcEngine::State>("VlcEngine::State");
    initialize();
}

VlcEngine::~VlcEngine()
{
    m_shuttingDown.store(true, std::memory_order_release);
    shutdown();
}

bool VlcEngine::initialize()
{
    const char* const arguments[] = {
        "--no-video",
        "--no-osd",
        "--quiet",
    };

    m_instance = libvlc_new(3, arguments);
    if (m_instance == nullptr) {
        m_initializationError = tr("Impossible de créer l'instance libVLC.");
        m_state.store(State::Error, std::memory_order_release);
        return false;
    }

    m_player = libvlc_media_player_new(m_instance);
    if (m_player == nullptr) {
        m_initializationError = tr("Impossible de créer le lecteur libVLC.");
        shutdown();
        m_state.store(State::Error, std::memory_order_release);
        return false;
    }

    m_eventManager = libvlc_media_player_event_manager(m_player);
    if (m_eventManager == nullptr) {
        m_initializationError = tr("Impossible d'accéder aux événements libVLC.");
        shutdown();
        m_state.store(State::Error, std::memory_order_release);
        return false;
    }

    for (const libvlc_event_type_t eventType : ObservedEvents) {
        if (libvlc_event_attach(m_eventManager, eventType, &VlcEngine::eventCallback, this) != 0) {
            m_initializationError = tr("Impossible d'attacher un événement libVLC.");
            shutdown();
            m_state.store(State::Error, std::memory_order_release);
            return false;
        }
    }

    return true;
}

void VlcEngine::shutdown() noexcept
{
    if (m_player != nullptr) {
        if (m_eventManager != nullptr) {
            for (const libvlc_event_type_t eventType : ObservedEvents) {
                (void)libvlc_event_detach(m_eventManager, eventType, &VlcEngine::eventCallback, this);
            }
        }

        (void)libvlc_media_player_stop(m_player);
        if (m_equalizer != nullptr) {
            (void)libvlc_media_player_set_equalizer(m_player, nullptr);
        }
        libvlc_media_player_release(m_player);
        m_player = nullptr;
        m_eventManager = nullptr;
    }

    if (m_equalizer != nullptr) {
        libvlc_audio_equalizer_release(m_equalizer);
        m_equalizer = nullptr;
    }

    if (m_instance != nullptr) {
        libvlc_release(m_instance);
        m_instance = nullptr;
    }

    m_equalizerEnabled = false;
    m_hasMedia.store(false, std::memory_order_release);
}

bool VlcEngine::isValid() const
{
    return m_instance != nullptr && m_player != nullptr && m_initializationError.isEmpty();
}

QString VlcEngine::initializationError() const
{
    return m_initializationError;
}

bool VlcEngine::hasMedia() const
{
    return m_hasMedia.load(std::memory_order_acquire);
}

bool VlcEngine::setMedia(const QUrl& source)
{
    if (!isValid()) {
        emit errorOccurred(m_initializationError);
        return false;
    }

    libvlc_media_t* newMedia = nullptr;

    if (source.isLocalFile()) {
        const QByteArray path = QDir::toNativeSeparators(source.toLocalFile()).toUtf8();
        if (!path.isEmpty()) {
            newMedia = libvlc_media_new_path(m_instance, path.constData());
        }
    } else if (source.isValid() && !source.scheme().isEmpty()) {
        const QByteArray location = source.toEncoded(QUrl::FullyEncoded);
        if (!location.isEmpty()) {
            newMedia = libvlc_media_new_location(m_instance, location.constData());
        }
    }

    if (newMedia == nullptr) {
        emit errorOccurred(tr("Impossible de charger le média '%1'.").arg(source.toString()));
        return false;
    }

    (void)libvlc_media_player_stop(m_player);

    // The player retains the new media and releases the previous one. Release
    // our creation reference immediately; the player owns the current media.
    libvlc_media_player_set_media(m_player, newMedia);
    libvlc_media_release(newMedia);
    if (m_equalizerEnabled && m_equalizer != nullptr) {
        (void)libvlc_media_player_set_equalizer(m_player, m_equalizer);
    }

    m_hasMedia.store(true, std::memory_order_release);
    transitionTo(State::Stopped);
    return true;
}

void VlcEngine::clearMedia()
{
    if (m_player == nullptr) {
        return;
    }

    (void)libvlc_media_player_stop(m_player);
    // Passer null libère le média retenu par le player. Les événements déjà
    // en file seront filtrés par processEvent grâce à m_hasMedia == false.
    libvlc_media_player_set_media(m_player, nullptr);
    m_hasMedia.store(false, std::memory_order_release);
    transitionTo(State::Idle);
}

void VlcEngine::play()
{
    if (!isValid() || !hasMedia()) {
        return;
    }

    if (libvlc_media_player_play(m_player) != 0) {
        transitionTo(State::Error);
        emit errorOccurred(tr("Impossible de démarrer la lecture."));
        return;
    }

    transitionTo(State::Opening);
}

void VlcEngine::setPaused(bool paused)
{
    if (!isValid() || !hasMedia()) {
        return;
    }

    libvlc_media_player_set_pause(m_player, paused ? 1 : 0);

    const State currentState = state();
    if (paused && (currentState == State::Playing || currentState == State::Opening)) {
        transitionTo(State::Paused);
    } else if (!paused && currentState == State::Paused) {
        transitionTo(State::Opening);
    }
}

void VlcEngine::togglePause()
{
    const State currentState = state();
    if (currentState == State::Playing || currentState == State::Opening) {
        setPaused(true);
    } else if (currentState == State::Paused) {
        setPaused(false);
    } else {
        play();
    }
}

void VlcEngine::stop()
{
    if (!isValid() || !hasMedia()) {
        return;
    }

    libvlc_media_player_stop(m_player);
    transitionTo(State::Stopped);
}

void VlcEngine::setPosition(double position)
{
    if (!isValid() || !hasMedia()) {
        return;
    }

    const float boundedPosition = static_cast<float>(clampedPosition(position));
    libvlc_media_player_set_position(m_player, boundedPosition);
}

void VlcEngine::setVolume(int requestedVolume)
{
    if (!isValid()) {
        return;
    }

    const int boundedVolume = std::clamp(requestedVolume, 0, 100);
    if (libvlc_audio_set_volume(m_player, boundedVolume) != 0) {
        emit errorOccurred(tr("Impossible de modifier le volume."));
    }
}

int VlcEngine::volume() const
{
    if (!isValid()) {
        return 0;
    }

    const int currentVolume = libvlc_audio_get_volume(m_player);
    return currentVolume < 0 ? 0 : std::clamp(currentVolume, 0, 100);
}

void VlcEngine::setMuted(bool muted)
{
    if (!isValid()) {
        return;
    }

    libvlc_audio_set_mute(m_player, muted ? 1 : 0);
}

bool VlcEngine::isMuted() const
{
    return isValid() && libvlc_audio_get_mute(m_player) > 0;
}

qint64 VlcEngine::timeMs() const
{
    if (!isValid() || !hasMedia()) {
        return 0;
    }

    const libvlc_time_t currentTime = libvlc_media_player_get_time(m_player);
    return currentTime < 0 ? 0 : static_cast<qint64>(currentTime);
}

qint64 VlcEngine::durationMs() const
{
    if (!isValid() || !hasMedia()) {
        return 0;
    }

    const libvlc_time_t duration = libvlc_media_player_get_length(m_player);
    return duration < 0 ? 0 : static_cast<qint64>(duration);
}

VlcEngine::State VlcEngine::state() const
{
    return m_state.load(std::memory_order_acquire);
}

bool VlcEngine::setEqualizerEnabled(bool enabled)
{
    if (!isValid()) {
        return false;
    }

    if (enabled && m_equalizerEnabled && m_equalizer != nullptr) {
        return true;
    }

    if (!enabled) {
        if (libvlc_media_player_set_equalizer(m_player, nullptr) != 0) {
            emit errorOccurred(tr("Impossible de désactiver l'égaliseur."));
            return false;
        }
        m_equalizerEnabled = false;
        return true;
    }

    if (m_equalizer == nullptr) {
        libvlc_equalizer_t* newEqualizer = libvlc_audio_equalizer_new();
        if (newEqualizer == nullptr) {
            emit errorOccurred(tr("Impossible de créer l'égaliseur libVLC."));
            return false;
        }

        if (!applyEqualizerSettings(newEqualizer)) {
            libvlc_audio_equalizer_release(newEqualizer);
            emit errorOccurred(tr("Impossible d'initialiser l'égaliseur libVLC."));
            return false;
        }
        m_equalizer = newEqualizer;
    }

    if (libvlc_media_player_set_equalizer(m_player, m_equalizer) != 0) {
        emit errorOccurred(tr("Impossible d'activer l'égaliseur."));
        return false;
    }

    m_equalizerEnabled = true;
    return true;
}

void VlcEngine::setPreamp(double requestedPreamp)
{
    m_preamp = clampedGain(requestedPreamp);
    if (m_equalizer == nullptr) {
        return;
    }

    if (libvlc_audio_equalizer_set_preamp(m_equalizer, static_cast<float>(m_preamp)) != 0) {
        emit errorOccurred(tr("Impossible de modifier le préampli de l'égaliseur."));
        return;
    }

    if (m_equalizerEnabled
        && libvlc_media_player_set_equalizer(m_player, m_equalizer) != 0) {
        emit errorOccurred(tr("Impossible d'appliquer le préampli de l'égaliseur."));
    }
}

void VlcEngine::setBandGain(int index, double gain)
{
    if (index < 0 || static_cast<std::size_t>(index) >= BandCount) {
        return;
    }

    const std::size_t bandIndex = static_cast<std::size_t>(index);
    m_bandGains[bandIndex] = clampedGain(gain);

    if (m_equalizer == nullptr) {
        return;
    }

    if (libvlc_audio_equalizer_set_amp_at_index(m_equalizer,
                                                static_cast<float>(m_bandGains[bandIndex]),
                                                static_cast<unsigned int>(bandIndex))
        != 0) {
        emit errorOccurred(tr("Impossible de modifier une bande de l'égaliseur."));
        return;
    }

    if (m_equalizerEnabled
        && libvlc_media_player_set_equalizer(m_player, m_equalizer) != 0) {
        emit errorOccurred(tr("Impossible d'appliquer une bande de l'égaliseur."));
    }
}

double VlcEngine::preamp() const
{
    return m_preamp;
}

double VlcEngine::bandGain(int index) const
{
    if (index < 0 || static_cast<std::size_t>(index) >= BandCount) {
        return 0.0;
    }

    return m_bandGains[static_cast<std::size_t>(index)];
}

int VlcEngine::bandCount()
{
    return static_cast<int>(BandCount);
}

double VlcEngine::bandFrequency(int index)
{
    static constexpr std::array<double, BandCount> frequencies = {
        60.0, 170.0, 310.0, 600.0, 1000.0,
        3000.0, 6000.0, 12000.0, 14000.0, 16000.0,
    };

    if (index < 0 || static_cast<std::size_t>(index) >= BandCount) {
        return 0.0;
    }

    return frequencies[static_cast<std::size_t>(index)];
}

bool VlcEngine::applyEqualizerSettings(libvlc_equalizer_t* equalizer) const
{
    if (libvlc_audio_equalizer_set_preamp(equalizer, static_cast<float>(m_preamp)) != 0) {
        return false;
    }

    for (std::size_t index = 0; index < BandCount; ++index) {
        if (libvlc_audio_equalizer_set_amp_at_index(equalizer,
                                                    static_cast<float>(m_bandGains[index]),
                                                    static_cast<unsigned int>(index))
            != 0) {
            return false;
        }
    }

    return true;
}

void VlcEngine::transitionTo(State newState)
{
    const State previousState = m_state.exchange(newState, std::memory_order_acq_rel);
    if (previousState == newState) {
        return;
    }

    emit stateChanged(newState);
    if (newState == State::Ended) {
        emit mediaEnded();
    }
}

void VlcEngine::processEvent(int eventType)
{
    if (m_shuttingDown.load(std::memory_order_acquire) || !isValid()) {
        return;
    }

    const bool mediaPresent = hasMedia();
    State newState = State::Idle;
    switch (eventType) {
    case libvlc_MediaPlayerNothingSpecial:
        newState = mediaPresent ? State::Stopped : State::Idle;
        break;
    case libvlc_MediaPlayerOpening:
    case libvlc_MediaPlayerBuffering:
        if (!mediaPresent) {
            return;
        }
        newState = State::Opening;
        break;
    case libvlc_MediaPlayerPlaying:
        if (!mediaPresent) {
            return;
        }
        newState = State::Playing;
        break;
    case libvlc_MediaPlayerPaused:
        if (!mediaPresent) {
            return;
        }
        newState = State::Paused;
        break;
    case libvlc_MediaPlayerStopped:
        newState = mediaPresent ? State::Stopped : State::Idle;
        break;
    case libvlc_MediaPlayerEndReached:
        if (!mediaPresent) {
            return;
        }
        newState = State::Ended;
        break;
    case libvlc_MediaPlayerEncounteredError:
        if (!mediaPresent) {
            return;
        }
        newState = State::Error;
        break;
    default:
        return;
    }

    transitionTo(newState);
    if (eventType == libvlc_MediaPlayerEncounteredError) {
        emit errorOccurred(tr("libVLC a signalé une erreur de lecture."));
    }
}

void VlcEngine::eventCallback(const libvlc_event_t* event, void* userData)
{
    if (event == nullptr || userData == nullptr) {
        return;
    }

    auto* self = static_cast<VlcEngine*>(userData);
    if (self->m_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }

    const int eventType = event->type;
    (void)QMetaObject::invokeMethod(
        self,
        [self, eventType]() {
            self->processEvent(eventType);
        },
        Qt::QueuedConnection);
}
