#include <algorithm>
#include "niri.h"
#include <QDebug>
#include <QJsonObject>
#include <QJsonArray>

Q_LOGGING_CATEGORY(qmlNiri, "qml.niri")

Niri::Niri(QObject *parent)
    : QObject(parent)
    , m_ipcClient(new IPCClient(this))
    , m_workspaceModel(new WorkspaceModel(this))
    , m_windowModel(new WindowModel(this))
    , m_outputModel(new OutputModel(this))
{
    // Wire up IPC client signals
    QObject::connect(m_ipcClient, &IPCClient::connected,
                     this, &Niri::connected);
    QObject::connect(m_ipcClient, &IPCClient::disconnected,
                     this, &Niri::disconnected);
    QObject::connect(m_ipcClient, &IPCClient::errorOccurred,
                     this, &Niri::errorOccurred);
    QObject::connect(m_ipcClient, &IPCClient::eventReceived,
                     this, &Niri::rawEventReceived);
    QObject::connect(m_ipcClient, &IPCClient::eventReceived,
                     this, &Niri::handleEvent);

    // Wire events to workspace model
    QObject::connect(m_ipcClient, &IPCClient::eventReceived,
                     m_workspaceModel, &WorkspaceModel::handleEvent);

    // Wire events to window model
    QObject::connect(m_ipcClient, &IPCClient::eventReceived,
                     m_windowModel, &WindowModel::handleEvent);

    // Forward focused window changes
    QObject::connect(m_windowModel, &WindowModel::focusedWindowChanged,
                     this, &Niri::focusedWindowChanged);

    QObject::connect(m_ipcClient, &IPCClient::connected, this, &Niri::onConnected);

    // niri has no output events, so outputs are re-fetched (debounced) whenever
    // something that may have changed them happens.
    m_outputRefreshTimer.setSingleShot(true);
    m_outputRefreshTimer.setInterval(100);
    QObject::connect(&m_outputRefreshTimer, &QTimer::timeout, this, &Niri::refreshOutputs);

    // Focused output follows the focused workspace.
    QObject::connect(m_workspaceModel, &WorkspaceModel::focusedWorkspaceChanged,
                     this, &Niri::updateFocusedOutput);
    QObject::connect(m_outputModel, &OutputModel::countChanged,
                     this, &Niri::updateFocusedOutput);

    // Per-output active workspace/window.
    for (QAbstractItemModel *model : {static_cast<QAbstractItemModel *>(m_workspaceModel),
                                      static_cast<QAbstractItemModel *>(m_windowModel),
                                      static_cast<QAbstractItemModel *>(m_outputModel)}) {
        QObject::connect(model, &QAbstractItemModel::modelReset, this, &Niri::updateActiveWindows);
        QObject::connect(model, &QAbstractItemModel::dataChanged, this, &Niri::updateActiveWindows);
        QObject::connect(model, &QAbstractItemModel::rowsInserted, this, &Niri::updateActiveWindows);
        QObject::connect(model, &QAbstractItemModel::rowsRemoved, this, &Niri::updateActiveWindows);
    }
}

Niri::~Niri()
{
}

bool Niri::connect()
{
    return m_ipcClient->connect();
}

bool Niri::isConnected() const
{
    return m_ipcClient->isConnected();
}

void Niri::handleEvent(const QJsonObject &event)  {
    if (event.contains("OverviewOpenedOrClosed")) {
        m_overviewOpen = event["OverviewOpenedOrClosed"].toObject()["is_open"].toBool();
        emit overviewOpenChanged();
    }
    // Workspaces move around on output hotplug/enable/disable.
    else if (event.contains("WorkspacesChanged") || event.contains("ConfigLoaded")) {
        m_outputRefreshTimer.start();
    }
}

void Niri::onConnected()
{
    refreshOutputs();

    // Probe for virtual output support (niri-vout): stock niri fails to parse the request,
    // niri-vout fails with "output not found".
    QString error;
    QJsonObject probe{{"name", "qml-niri-virtual-output-probe"}};
    m_ipcClient->sendRequest(QJsonObject{{"RemoveVirtualOutput", probe}}, &error);
    bool supported = !error.startsWith("error parsing request");
    if (supported != m_virtualOutputsSupported) {
        m_virtualOutputsSupported = supported;
        emit virtualOutputsSupportedChanged();
    }
}

void Niri::refreshOutputs()
{
    m_outputRefreshTimer.stop();
    if (auto reply = m_ipcClient->sendRequest(QStringLiteral("Outputs")))
        m_outputModel->setOutputs((*reply)["Outputs"].toObject());
}

void Niri::updateFocusedOutput()
{
    Workspace *ws = m_workspaceModel->focusedWorkspace();
    QString name = ws ? ws->output : m_focusedOutputName;
    m_outputModel->setFocusedOutput(name);

    Output *out = m_outputModel->findByName(name);
    if (name != m_focusedOutputName || out != m_focusedOutput) {
        m_focusedOutputName = name;
        m_focusedOutput = out;
        emit focusedOutputChanged();
    }
}

void Niri::updateActiveWindows()
{
    const auto &workspaces = m_workspaceModel->workspaces();
    for (Output *out : m_outputModel->outputs()) {
        auto it = std::find_if(workspaces.begin(), workspaces.end(), [out](const Workspace *ws) {
            return ws->isActive && ws->output == out->name();
        });
        Workspace *ws = it != workspaces.end() ? *it : nullptr;
        Window *win = ws && ws->activeWindowId ? m_windowModel->findById(ws->activeWindowId) : nullptr;
        out->setActive(ws, win);
    }
}

bool Niri::sendOutputAction(const QString &output, const QJsonValue &action)
{
    if (output.isEmpty())
        return false;
    QJsonObject request{{"Output", QJsonObject{{"output", output}, {"action", action}}}};
    auto reply = m_ipcClient->sendRequest(request);
    // Output changes are applied asynchronously by niri.
    m_outputRefreshTimer.start();
    return reply && (*reply)["OutputConfigChanged"].toString() == QLatin1String("Applied");
}

bool Niri::setOutputEnabled(const QString &output, bool enabled)
{
    return sendOutputAction(output, enabled ? "On" : "Off");
}

static QJsonObject configuredMode(int width, int height, double refreshRate)
{
    return {{"width", width},
            {"height", height},
            {"refresh", refreshRate > 0 ? QJsonValue(refreshRate) : QJsonValue()}};
}

bool Niri::setOutputMode(const QString &output, int width, int height, double refreshRate)
{
    QJsonObject mode{{"Specific", configuredMode(width, height, refreshRate)}};
    return sendOutputAction(output, QJsonObject{{"Mode", QJsonObject{{"mode", mode}}}});
}

bool Niri::setOutputModeAuto(const QString &output)
{
    return sendOutputAction(output, QJsonObject{{"Mode", QJsonObject{{"mode", "Automatic"}}}});
}

bool Niri::setOutputCustomMode(const QString &output, int width, int height, double refreshRate)
{
    QJsonObject mode = configuredMode(width, height, refreshRate);
    return sendOutputAction(output, QJsonObject{{"CustomMode", QJsonObject{{"mode", mode}}}});
}

bool Niri::setOutputScale(const QString &output, double scale)
{
    QJsonValue value = scale > 0 ? QJsonValue(QJsonObject{{"Specific", scale}}) : QJsonValue("Automatic");
    return sendOutputAction(output, QJsonObject{{"Scale", QJsonObject{{"scale", value}}}});
}

bool Niri::setOutputTransform(const QString &output, const QString &transform)
{
    return sendOutputAction(output, QJsonObject{{"Transform", QJsonObject{{"transform", transform}}}});
}

bool Niri::setOutputPosition(const QString &output, int x, int y)
{
    QJsonObject position{{"Specific", QJsonObject{{"x", x}, {"y", y}}}};
    return sendOutputAction(output, QJsonObject{{"Position", QJsonObject{{"position", position}}}});
}

bool Niri::setOutputPositionAuto(const QString &output)
{
    return sendOutputAction(output, QJsonObject{{"Position", QJsonObject{{"position", "Automatic"}}}});
}

bool Niri::setOutputVrr(const QString &output, bool enabled, bool onDemand)
{
    QJsonObject vrr{{"vrr", enabled}, {"on_demand", onDemand}};
    return sendOutputAction(output, QJsonObject{{"Vrr", QJsonObject{{"vrr", vrr}}}});
}

bool Niri::setOutputMaxBpc(const QString &output, int maxBpc)
{
    QJsonObject action{{"max_bpc", QString::number(maxBpc)}};
    return sendOutputAction(output, QJsonObject{{"MaxBpc", action}});
}

QString Niri::createVirtualOutput(const QString &name, int width, int height, int refreshRate)
{
    auto optional = [](auto v, bool set) { return set ? QJsonValue(v) : QJsonValue(); };
    QJsonObject args{{"name", optional(name, !name.isEmpty())},
                     {"width", optional(width, width > 0)},
                     {"height", optional(height, height > 0)},
                     {"refresh_rate", optional(refreshRate, refreshRate > 0)}};
    auto reply = m_ipcClient->sendRequest(QJsonObject{{"CreateVirtualOutput", args}});
    m_outputRefreshTimer.start();
    return reply ? (*reply)["VirtualOutputCreated"].toString() : QString();
}

bool Niri::removeVirtualOutput(const QString &name)
{
    if (name.isEmpty())
        return false;
    bool ok = m_ipcClient->sendRequest(QJsonObject{{"RemoveVirtualOutput", QJsonObject{{"name", name}}}}).has_value();
    m_outputRefreshTimer.start();
    return ok;
}

void Niri::focusMonitor(const QString &output)
{
    if (output.isEmpty())
        return;
    sendAction(QJsonObject{{"FocusMonitor", QJsonObject{{"output", output}}}});
}

void Niri::loadConfigFile(const QString &path)
{
    QJsonValue value = path.isEmpty() ? QJsonValue() : QJsonValue(path);
    sendAction(QJsonObject{{"LoadConfigFile", QJsonObject{{"path", value}}}});
}

void Niri::focusWorkspace(int index)
{
    QJsonObject reference;
    reference["Index"] = index;

    QJsonObject action;
    action["FocusWorkspace"] = QJsonObject{{"reference", reference}};

    sendAction(action);
}

void Niri::focusWorkspaceById(quint64 id)
{
    QJsonObject reference;
    reference["Id"] = QJsonValue::fromVariant(id);

    QJsonObject action;
    action["FocusWorkspace"] = QJsonObject{{"reference", reference}};

    sendAction(action);
}

void Niri::focusWorkspaceByName(const QString &name)
{
    QJsonObject reference;
    reference["Name"] = name;

    QJsonObject action;
    action["FocusWorkspace"] = QJsonObject{{"reference", reference}};

    sendAction(action);
}

void Niri::focusWindow(quint64 id)
{
    QJsonObject action;
    action["FocusWindow"] = QJsonObject{{"id", QJsonValue::fromVariant(id)}};

    sendAction(action);
}

Window* Niri::focusedWindow() const
{
    return m_windowModel->focusedWindow();
}

void Niri::closeWindow(quint64 id)
{
    QJsonObject action;
    action["CloseWindow"] = QJsonObject{{"id", QJsonValue::fromVariant(id)}};

    sendAction(action);
}

void Niri::closeWindowOrFocused(quint64 id)
{
    QJsonObject action;
    if (id == 0) {
        action["CloseWindow"] = QJsonObject{{"id", QJsonValue()}};
    } else {
        action["CloseWindow"] = QJsonObject{{"id", QJsonValue::fromVariant(id)}};
    }

    sendAction(action);
}

void Niri::sendAction(const QJsonObject &action)
{
    if (!isConnected()) {
        qWarning() << "Cannot send action: not connected to niri";
        return;
    }

    QJsonObject request;
    request["Action"] = action;

    m_ipcClient->sendRequest(request);
}
