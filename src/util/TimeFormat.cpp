#include "TimeFormat.hpp"

namespace TimeFormat {

QString toString(qint64 milliseconds)
{
    // Une durée nulle ou négative représente une durée inconnue.
    if (milliseconds <= 0) {
        return QStringLiteral("--:--");
    }

    const qint64 totalSeconds = milliseconds / 1000;
    const qint64 seconds = totalSeconds % 60;
    const qint64 totalMinutes = totalSeconds / 60;
    const qint64 minutes = totalMinutes % 60;
    const qint64 hours = totalMinutes / 60;

    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }

    return QStringLiteral("%1:%2")
        .arg(totalMinutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

} // namespace TimeFormat
