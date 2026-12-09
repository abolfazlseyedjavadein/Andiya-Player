#pragma once

#include <QNetworkAccessManager>
#include <QObject>

class UpdateChecker final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString availableVersion READ availableVersion NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool storeManaged READ storeManaged CONSTANT)

public:
    explicit UpdateChecker(bool runAutomaticChecks, QObject *parent = nullptr);
    QString message() const { return m_message; }
    QString availableVersion() const { return m_availableVersion; }
    bool busy() const { return m_busy; }
    bool storeManaged() const;
    Q_INVOKABLE void check();

signals:
    void changed();
    void updateFound(QString version);

private:
    QNetworkAccessManager m_network;
    QString m_message;
    QString m_availableVersion;
    bool m_busy = false;
};
