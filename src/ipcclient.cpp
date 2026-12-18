#include "ipcclient.h"
#include <QJsonObject>
#include <QJsonDocument>
#include <QProcessEnvironment>
#include <QDebug>
#include <QLoggingCategory>

Q_DECLARE_LOGGING_CATEGORY(qmlNiri)

IPCClient::IPCClient(QObject *parent)
    : QObject(parent)
    , m_eventSocket(new QLocalSocket(this))
    , m_requestSocket(new QLocalSocket(this))
{
    QObject::connect(m_eventSocket, &QLocalSocket::readyRead,
                     this, &IPCClient::onReadyRead);
    QObject::connect(m_eventSocket, &QLocalSocket::errorOccurred,
                     this, &IPCClient::onSocketError);
    QObject::connect(m_eventSocket, &QLocalSocket::disconnected,
                     this, &IPCClient::disconnected);
}

IPCClient::~IPCClient()
{
    if (m_eventSocket->isOpen()) {
        m_eventSocket->close();
    }
    if (m_requestSocket->isOpen()) {
        m_requestSocket->close();
    }
}

bool IPCClient::connect()
{
    m_socketPath = QProcessEnvironment::systemEnvironment().value("NIRI_SOCKET");

    if (m_socketPath.isEmpty()) {
        emit errorOccurred("NIRI_SOCKET environment variable not set");
        return false;
    }

    qDebug(qmlNiri) << "Connecting to niri socket for events:" << m_socketPath;
    m_eventSocket->connectToServer(m_socketPath);

    if (!m_eventSocket->waitForConnected(1000)) {
        emit errorOccurred("Failed to connect event socket: " + m_eventSocket->errorString());
        return false;
    }

    qDebug(qmlNiri) << "Connecting to niri socket for requests:" << m_socketPath;
    m_requestSocket->connectToServer(m_socketPath);

    if (!m_requestSocket->waitForConnected(1000)) {
        emit errorOccurred("Failed to connect request socket: " + m_requestSocket->errorString());
        m_eventSocket->close();
        return false;
    }

    qDebug(qmlNiri) << "Listening to niri event stream ...";
    QByteArray data = "\"EventStream\"\n";
    qint64 written = m_eventSocket->write(data);
    if (written != data.size()) {
        emit errorOccurred("Failed to write event stream request");
        return false;
    }
    m_eventSocket->flush();

    emit connected();
    return true;
}

bool IPCClient::isConnected() const
{
    return m_eventSocket && m_eventSocket->state() == QLocalSocket::ConnectedState &&
           m_requestSocket && m_requestSocket->state() == QLocalSocket::ConnectedState;
}

std::nullopt_t IPCClient::fail(const QString &message, QString *error)
{
    if (error)
        *error = message;
    else
        emit errorOccurred(message);
    return std::nullopt;
}

std::optional<QJsonValue> IPCClient::sendRequest(const QJsonValue &request, QString *error)
{
    if (!m_requestSocket || m_requestSocket->state() != QLocalSocket::ConnectedState)
        return fail("Request socket not connected", error);

    // Unit requests (e.g. "Outputs") are bare JSON strings, which QJsonDocument can't hold.
    QByteArray data = request.isString()
        ? '"' + request.toString().toUtf8() + '"'
        : QJsonDocument(request.toObject()).toJson(QJsonDocument::Compact);
    data += "\n";

    qDebug(qmlNiri) << "Sending request:" << data;

    // Drop any stale reply left over from a previous timed out request.
    m_requestSocket->readAll();

    if (m_requestSocket->write(data) != data.size())
        return fail("Failed to write request", error);
    m_requestSocket->flush();

    // Wait for and read the full reply line (blocking, but should be fast)
    while (!m_requestSocket->canReadLine()) {
        if (!m_requestSocket->waitForReadyRead(1000))
            return fail("Timed out waiting for reply to " + QString::fromUtf8(data.trimmed()), error);
    }

    QByteArray response = m_requestSocket->readLine();
    qDebug(qmlNiri) << "Response:" << response;

    QJsonParseError parseError;
    QJsonObject responseObj = QJsonDocument::fromJson(response, &parseError).object();
    if (parseError.error != QJsonParseError::NoError)
        return fail("Failed to parse reply: " + parseError.errorString(), error);

    if (responseObj.contains("Err"))
        return fail(responseObj["Err"].toString(), error);

    return responseObj["Ok"];
}

void IPCClient::onReadyRead()
{
    m_readBuffer.append(m_eventSocket->readAll());

    // Process complete lines (events are newline-delimited)
    int newlinePos;
    while ((newlinePos = m_readBuffer.indexOf('\n')) != -1) {
        QByteArray line = m_readBuffer.left(newlinePos);
        m_readBuffer.remove(0, newlinePos + 1);

        qDebug(qmlNiri) << "Event Received: " << line;

        QJsonParseError parseError;
        QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);

        if (parseError.error != QJsonParseError::NoError) {
            qWarning(qmlNiri) << "JSON parse error:" << parseError.errorString();
            continue;
        }

        if (doc.isObject()) {
            QJsonObject obj = doc.object();

            // First response is the Reply to EventStream request
            if (obj.contains("Ok") || obj.contains("Err")) {
                if (obj.contains("Err")) {
                    emit errorOccurred("Event stream request failed: " +
                                      obj["Err"].toString());
                }
                continue;
            }

            // Subsequent messages are Events
            emit eventReceived(obj);
        }
    }
}

void IPCClient::onSocketError()
{
    emit errorOccurred(m_eventSocket->errorString());
}
