#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QVersionNumber>
#ifdef Q_OS_WIN
#include <windows.h>
#include <appmodel.h>
#endif

bool UpdateChecker::storeManaged() const
{
#ifdef Q_OS_WIN
    UINT32 length = 0;
    return GetCurrentPackageFullName(&length, nullptr) == ERROR_INSUFFICIENT_BUFFER;
#else
    return false;
#endif
}

UpdateChecker::UpdateChecker(bool runAutomaticChecks, QObject *parent) : QObject(parent)
{
    if (!runAutomaticChecks || storeManaged())
        return;
    const auto cached = QSettings().value("updates/availableVersion").toString();
    if (QVersionNumber::fromString(cached) > QVersionNumber::fromString(QCoreApplication::applicationVersion())) {
        m_availableVersion = QVersionNumber::fromString(cached).toString();
        m_message = tr("Andiya %1 is available.").arg(m_availableVersion);
    }
    auto checkIfDue = [this] {
        const auto last = QSettings().value("updates/lastAttempt").toDateTime();
        const auto now = QDateTime::currentDateTimeUtc();
        if (!last.isValid() || last > now || last.addDays(1) <= now)
            check();
    };
    QTimer::singleShot(3000, this, checkIfDue);
    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, checkIfDue);
    timer->start(60 * 60 * 1000);
}

void UpdateChecker::check()
{
    if (m_busy || storeManaged())
        return;
    QSettings().setValue("updates/lastAttempt", QDateTime::currentDateTimeUtc());
    m_busy = true;
    m_message = tr("Checking for updates…");
    emit changed();
    QNetworkRequest request(QUrl(QStringLiteral("https://api.github.com/repos/abolfazlseyedjavadein/Andiya-Player/releases/latest")));
    request.setRawHeader("User-Agent", "Andiya-UpdateChecker");
    request.setTransferTimeout(15000);
    auto *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const auto release = QJsonDocument::fromJson(reply->readAll()).object();
        const QString tag = release.value("tag_name").toString();
        static const QRegularExpression stableTag(QStringLiteral("^v([0-9]+\\.[0-9]+\\.[0-9]+)$"));
        const auto match = stableTag.match(tag);
        const auto previous = m_availableVersion;
        if (reply->error() != QNetworkReply::NoError || !match.hasMatch()
            || release.value("draft").toBool(true) || release.value("prerelease").toBool(true)) {
            m_message = tr("Couldn’t check for updates. Try again later.");
        } else {
            const auto version = match.captured(1);
            const auto current = QVersionNumber::fromString(QCoreApplication::applicationVersion());
            m_availableVersion = QVersionNumber::fromString(version) > current ? version : QString{};
            QSettings().setValue("updates/availableVersion", m_availableVersion);
            m_message = m_availableVersion.isEmpty() ? tr("Andiya is up to date.")
                                                     : tr("Andiya %1 is available.").arg(version);
        }
        reply->deleteLater();
        m_busy = false;
        emit changed();
        if (!m_availableVersion.isEmpty() && m_availableVersion != previous)
            emit updateFound(m_availableVersion);
    });
}
