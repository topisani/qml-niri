#pragma once

#include <QLoggingCategory>
#include <QObject>
#include <QTimer>
#include <optional>
#include "ipcclient.h"
#include "outputmodel.h"
#include "workspacemodel.h"
#include "windowmodel.h"
#include <QtQmlIntegration/qqmlintegration.h>

Q_DECLARE_LOGGING_CATEGORY(qmlNiri)

class Niri : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(WorkspaceModel* workspaces READ workspaces CONSTANT)
    Q_PROPERTY(WindowModel* windows READ windows CONSTANT)
    Q_PROPERTY(OutputModel* outputs READ outputs CONSTANT)
    Q_PROPERTY(Output* focusedOutput READ focusedOutput NOTIFY focusedOutputChanged)
    Q_PROPERTY(QString focusedOutputName READ focusedOutputName NOTIFY focusedOutputChanged)
    Q_PROPERTY(bool virtualOutputsSupported READ virtualOutputsSupported NOTIFY virtualOutputsSupportedChanged)
    Q_PROPERTY(Window* focusedWindow READ focusedWindow NOTIFY focusedWindowChanged)
    Q_PROPERTY(bool overviewOpen READ isOverviewOpen NOTIFY overviewOpenChanged)

public:
    explicit Niri(QObject *parent = nullptr);
    ~Niri();

    WorkspaceModel* workspaces() const { return m_workspaceModel; }
    WindowModel* windows() const { return m_windowModel; }
    OutputModel* outputs() const { return m_outputModel; }
    Output* focusedOutput() const { return m_focusedOutput; }
    QString focusedOutputName() const { return m_focusedOutputName; }
    bool virtualOutputsSupported() const { return m_virtualOutputsSupported; }
    Window* focusedWindow() const;
    bool isOverviewOpen() const { return m_overviewOpen; }

    Q_INVOKABLE bool connect();
    Q_INVOKABLE bool isConnected() const;

    Q_INVOKABLE void focusWorkspace(int index);
    Q_INVOKABLE void focusWorkspaceById(quint64 id);
    Q_INVOKABLE void focusWorkspaceByName(const QString &name);

    Q_INVOKABLE void focusWindow(quint64 id);
    Q_INVOKABLE void closeWindow(quint64 id);
    Q_INVOKABLE void closeWindowOrFocused(quint64 id = 0);

    Q_INVOKABLE void focusMonitor(const QString &output);
    Q_INVOKABLE void loadConfigFile(const QString &path = QString());

    // Outputs. The output list is re-fetched automatically; refreshOutputs() forces it.
    Q_INVOKABLE void refreshOutputs();
    Q_INVOKABLE bool setOutputEnabled(const QString &output, bool enabled);
    Q_INVOKABLE bool setOutputMode(const QString &output, int width, int height, double refreshRate = 0);
    Q_INVOKABLE bool setOutputModeAuto(const QString &output);
    Q_INVOKABLE bool setOutputCustomMode(const QString &output, int width, int height, double refreshRate);
    Q_INVOKABLE bool setOutputScale(const QString &output, double scale);
    Q_INVOKABLE bool setOutputTransform(const QString &output, const QString &transform);
    Q_INVOKABLE bool setOutputPosition(const QString &output, int x, int y);
    Q_INVOKABLE bool setOutputPositionAuto(const QString &output);
    Q_INVOKABLE bool setOutputVrr(const QString &output, bool enabled, bool onDemand = false);
    Q_INVOKABLE bool setOutputMaxBpc(const QString &output, int maxBpc);
    Q_INVOKABLE QString createVirtualOutput(const QString &name = QString(), int width = 0,
                                            int height = 0, int refreshRate = 0);
    Q_INVOKABLE bool removeVirtualOutput(const QString &name);

signals:
    void connected();
    void disconnected();
    void errorOccurred(const QString &error);
    void rawEventReceived(const QJsonObject &event);
    void focusedWindowChanged();
    void overviewOpenChanged();
    void focusedOutputChanged();
    void virtualOutputsSupportedChanged();

private:
    void sendAction(const QJsonObject &action);
    bool sendOutputAction(const QString &output, const QJsonValue &action);
    void handleEvent(const QJsonObject &event);
    void onConnected();
    void updateFocusedOutput();
    void updateActiveWindows();

    IPCClient *m_ipcClient = nullptr;
    WorkspaceModel *m_workspaceModel = nullptr;
    WindowModel *m_windowModel = nullptr;
    OutputModel *m_outputModel = nullptr;
    QTimer m_outputRefreshTimer;
    QString m_focusedOutputName;
    QPointer<Output> m_focusedOutput;
    bool m_overviewOpen = false;
    bool m_virtualOutputsSupported = false;
};
