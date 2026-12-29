#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include <array>
#include <atomic>
#include <cstddef>

struct libvlc_equalizer_t;
struct libvlc_event_manager_t;
struct libvlc_event_t;
struct libvlc_instance_t;
struct libvlc_media_player_t;

class VlcEngine : public QObject
{
    Q_OBJECT

public:
    enum class State {
        Idle,
        Opening,
        Playing,
        Paused,
        Stopped,
        Ended,
        Error
    };
    Q_ENUM(State)

    explicit VlcEngine(QObject* parent = nullptr);
    ~VlcEngine() override;

    bool isValid() const;
    QString initializationError() const;
    bool hasMedia() const;

    bool setMedia(const QUrl& source);
    void clearMedia();
    void play();
    void setPaused(bool paused);
    void togglePause();
    void stop();

    void setPosition(double position);
    void setVolume(int volume);
    int volume() const;
    void setMuted(bool muted);
    bool isMuted() const;

    qint64 timeMs() const;
    qint64 durationMs() const;
    State state() const;

    bool setEqualizerEnabled(bool enabled);
    void setPreamp(double preamp);
    void setBandGain(int index, double gain);
    double preamp() const;
    double bandGain(int index) const;

    static int bandCount();
    static double bandFrequency(int index);

signals:
    void stateChanged(VlcEngine::State state);
    void errorOccurred(const QString& message);
    void mediaEnded();

private:
    static constexpr std::size_t BandCount = 10;

    bool initialize();
    void shutdown() noexcept;
    void transitionTo(State newState);
    void processEvent(int eventType);
    bool applyEqualizerSettings(libvlc_equalizer_t* equalizer) const;

    static void eventCallback(const libvlc_event_t* event, void* userData);

    libvlc_instance_t* m_instance = nullptr;
    libvlc_media_player_t* m_player = nullptr;
    libvlc_event_manager_t* m_eventManager = nullptr; // Non-owning.
    libvlc_equalizer_t* m_equalizer = nullptr;

    QString m_initializationError;
    std::atomic<State> m_state{State::Idle};
    std::atomic<bool> m_hasMedia{false};
    std::atomic<bool> m_shuttingDown{false};

    bool m_equalizerEnabled = false;
    double m_preamp = 0.0;
    std::array<double, BandCount> m_bandGains{};
};
