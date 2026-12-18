#pragma once

#include <QAbstractListModel>
#include <QJsonObject>
#include <QPointer>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>
#include "windowmodel.h"
#include "workspacemodel.h"

class Output : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString make READ make NOTIFY changed)
    Q_PROPERTY(QString modelName READ modelName NOTIFY changed)
    Q_PROPERTY(QString serial READ serial NOTIFY changed)
    Q_PROPERTY(int physicalWidth READ physicalWidth NOTIFY changed)
    Q_PROPERTY(int physicalHeight READ physicalHeight NOTIFY changed)
    Q_PROPERTY(QVariantList modes READ modes NOTIFY changed)
    Q_PROPERTY(int currentMode READ currentMode NOTIFY changed)
    Q_PROPERTY(bool isCustomMode READ isCustomMode NOTIFY changed)
    Q_PROPERTY(bool vrrSupported READ vrrSupported NOTIFY changed)
    Q_PROPERTY(bool vrrEnabled READ vrrEnabled NOTIFY changed)
    Q_PROPERTY(bool isEnabled READ isEnabled NOTIFY changed)
    Q_PROPERTY(int logicalX READ logicalX NOTIFY changed)
    Q_PROPERTY(int logicalY READ logicalY NOTIFY changed)
    Q_PROPERTY(int logicalWidth READ logicalWidth NOTIFY changed)
    Q_PROPERTY(int logicalHeight READ logicalHeight NOTIFY changed)
    Q_PROPERTY(double outputScale READ outputScale NOTIFY changed)
    Q_PROPERTY(QString outputTransform READ outputTransform NOTIFY changed)
    Q_PROPERTY(int maxBpc READ maxBpc NOTIFY changed)
    Q_PROPERTY(bool isVirtual READ isVirtual NOTIFY changed)
    Q_PROPERTY(bool isFocused READ isFocused NOTIFY focusedChanged)
    Q_PROPERTY(Workspace *activeWorkspace READ activeWorkspace NOTIFY activeChanged)
    Q_PROPERTY(Window *activeWindow READ activeWindow NOTIFY activeChanged)

public:
    explicit Output(const QString &name, QObject *parent = nullptr)
        : QObject(parent), m_name(name) {}

    QString name() const { return m_name; }
    QString make() const { return m_make; }
    QString modelName() const { return m_modelName; }
    QString serial() const { return m_serial; }
    int physicalWidth() const { return m_physicalWidth; }
    int physicalHeight() const { return m_physicalHeight; }
    QVariantList modes() const { return m_modes; }
    int currentMode() const { return m_currentMode; }
    bool isCustomMode() const { return m_isCustomMode; }
    bool vrrSupported() const { return m_vrrSupported; }
    bool vrrEnabled() const { return m_vrrEnabled; }
    bool isEnabled() const { return m_isEnabled; }
    int logicalX() const { return m_logicalX; }
    int logicalY() const { return m_logicalY; }
    int logicalWidth() const { return m_logicalWidth; }
    int logicalHeight() const { return m_logicalHeight; }
    double outputScale() const { return m_outputScale; }
    QString outputTransform() const { return m_outputTransform; }
    int maxBpc() const { return m_maxBpc; }
    bool isVirtual() const { return m_isVirtual; }
    bool isFocused() const { return m_isFocused; }
    Workspace *activeWorkspace() const { return m_activeWorkspace; }
    Window *activeWindow() const { return m_activeWindow; }

    // Returns true if anything changed.
    bool update(const QJsonObject &obj);
    bool setFocused(bool focused);
    void setActive(Workspace *workspace, Window *window);

signals:
    void changed();
    void focusedChanged();
    void activeChanged();

private:
    QJsonObject m_json;
    QString m_name;
    QString m_make;
    QString m_modelName;
    QString m_serial;
    int m_physicalWidth = 0;
    int m_physicalHeight = 0;
    QVariantList m_modes;
    int m_currentMode = -1;
    bool m_isCustomMode = false;
    bool m_vrrSupported = false;
    bool m_vrrEnabled = false;
    bool m_isEnabled = false;
    int m_logicalX = 0;
    int m_logicalY = 0;
    int m_logicalWidth = 0;
    int m_logicalHeight = 0;
    double m_outputScale = 1.0;
    QString m_outputTransform = QStringLiteral("Normal");
    int m_maxBpc = 0;
    bool m_isVirtual = false;
    bool m_isFocused = false;
    QPointer<Workspace> m_activeWorkspace;
    QPointer<Window> m_activeWindow;
};

class OutputModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum OutputRoles {
        NameRole = Qt::UserRole + 1,
        MakeRole,
        ModelNameRole,
        SerialRole,
        PhysicalWidthRole,
        PhysicalHeightRole,
        ModesRole,
        CurrentModeRole,
        IsCustomModeRole,
        VrrSupportedRole,
        VrrEnabledRole,
        IsEnabledRole,
        LogicalXRole,
        LogicalYRole,
        LogicalWidthRole,
        LogicalHeightRole,
        OutputScaleRole,
        OutputTransformRole,
        MaxBpcRole,
        IsVirtualRole,
        IsFocusedRole,
        OutputRole
    };
    Q_ENUM(OutputRoles)

    explicit OutputModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE Output *get(int row) const;
    Q_INVOKABLE Output *findByName(const QString &name) const;

    const QList<Output *> &outputs() const { return m_outputs; }

    // Replace the state with a `Response::Outputs` map (name -> Output).
    void setOutputs(const QJsonObject &outputs);
    void setFocusedOutput(const QString &name);

signals:
    void countChanged();

private:
    QList<Output *> m_outputs;
    QString m_focusedName;
};
