#pragma once

#include <QObject>
#include <QLocalSocket>
#include <QSocketNotifier>
#include <QJsonDocument>
#include <QJsonValue>
#include <optional>

class IPCClient : public QObject
{
    Q_OBJECT

public:
    explicit IPCClient(QObject *parent = nullptr);
    ~IPCClient();

    bool connect();
    bool isConnected() const;
    // Sends a request and blocks for the reply. Returns the "Ok" payload, or nothing on
    // failure. Errors are stored in `error` if given, otherwise emitted as errorOccurred.
    std::optional<QJsonValue> sendRequest(const QJsonValue &request, QString *error = nullptr);

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &error);
    void eventReceived(const QJsonObject &event);

private slots:
    void onReadyRead();
    void onSocketError();

private:
    std::nullopt_t fail(const QString &message, QString *error);

    QLocalSocket *m_eventSocket = nullptr;
    QLocalSocket *m_requestSocket = nullptr;
    QByteArray m_readBuffer;
    QString m_socketPath;
};
