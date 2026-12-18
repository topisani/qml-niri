#include <algorithm>
#include <QJsonArray>
#include "outputmodel.h"

bool Output::update(const QJsonObject &obj)
{
    if (obj == m_json)
        return false;
    m_json = obj;

    m_make = obj["make"].toString();
    m_modelName = obj["model"].toString();
    m_serial = obj["serial"].toString();

    QJsonArray physicalSize = obj["physical_size"].toArray();
    m_physicalWidth = physicalSize.size() == 2 ? physicalSize[0].toInt() : 0;
    m_physicalHeight = physicalSize.size() == 2 ? physicalSize[1].toInt() : 0;

    m_modes.clear();
    for (const QJsonValue &value : obj["modes"].toArray()) {
        QJsonObject mode = value.toObject();
        m_modes.append(QVariantMap{
            {"width", mode["width"].toInt()},
            {"height", mode["height"].toInt()},
            {"refreshRate", mode["refresh_rate"].toInt()},
            {"isPreferred", mode["is_preferred"].toBool()},
        });
    }

    QJsonValue currentMode = obj["current_mode"];
    m_currentMode = currentMode.isNull() ? -1 : currentMode.toInt();
    m_isCustomMode = obj["is_custom_mode"].toBool();
    m_vrrSupported = obj["vrr_supported"].toBool();
    m_vrrEnabled = obj["vrr_enabled"].toBool();

    QJsonObject logical = obj["logical"].toObject();
    m_isEnabled = !logical.isEmpty();
    m_logicalX = logical["x"].toInt();
    m_logicalY = logical["y"].toInt();
    m_logicalWidth = logical["width"].toInt();
    m_logicalHeight = logical["height"].toInt();
    m_outputScale = logical["scale"].toDouble(1.0);
    m_outputTransform = logical["transform"].toString(QStringLiteral("Normal"));

    m_maxBpc = obj["max_bpc"].toInt();

    // Virtual outputs created by niri (CreateVirtualOutput) report make "niri" and
    // use the connector name as model.
    m_isVirtual = m_make == QLatin1String("niri") && m_modelName == m_name;

    emit changed();
    return true;
}

bool Output::setFocused(bool focused)
{
    if (m_isFocused == focused)
        return false;
    m_isFocused = focused;
    emit focusedChanged();
    return true;
}

void Output::setActive(Workspace *workspace, Window *window)
{
    if (m_activeWorkspace == workspace && m_activeWindow == window)
        return;
    m_activeWorkspace = workspace;
    m_activeWindow = window;
    emit activeChanged();
}

OutputModel::OutputModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int OutputModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid())
        return 0;
    return m_outputs.count();
}

QVariant OutputModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_outputs.count())
        return QVariant();

    const Output *out = m_outputs.at(index.row());

    switch (role) {
    case NameRole:
        return out->name();
    case MakeRole:
        return out->make();
    case ModelNameRole:
        return out->modelName();
    case SerialRole:
        return out->serial();
    case PhysicalWidthRole:
        return out->physicalWidth();
    case PhysicalHeightRole:
        return out->physicalHeight();
    case ModesRole:
        return out->modes();
    case CurrentModeRole:
        return out->currentMode();
    case IsCustomModeRole:
        return out->isCustomMode();
    case VrrSupportedRole:
        return out->vrrSupported();
    case VrrEnabledRole:
        return out->vrrEnabled();
    case IsEnabledRole:
        return out->isEnabled();
    case LogicalXRole:
        return out->logicalX();
    case LogicalYRole:
        return out->logicalY();
    case LogicalWidthRole:
        return out->logicalWidth();
    case LogicalHeightRole:
        return out->logicalHeight();
    case OutputScaleRole:
        return out->outputScale();
    case OutputTransformRole:
        return out->outputTransform();
    case MaxBpcRole:
        return out->maxBpc();
    case IsVirtualRole:
        return out->isVirtual();
    case IsFocusedRole:
        return out->isFocused();
    default:
        return QVariant::fromValue(const_cast<Output *>(out));
    }
}

QHash<int, QByteArray> OutputModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[NameRole] = "name";
    roles[MakeRole] = "make";
    roles[ModelNameRole] = "modelName";
    roles[SerialRole] = "serial";
    roles[PhysicalWidthRole] = "physicalWidth";
    roles[PhysicalHeightRole] = "physicalHeight";
    roles[ModesRole] = "modes";
    roles[CurrentModeRole] = "currentMode";
    roles[IsCustomModeRole] = "isCustomMode";
    roles[VrrSupportedRole] = "vrrSupported";
    roles[VrrEnabledRole] = "vrrEnabled";
    roles[IsEnabledRole] = "isEnabled";
    roles[LogicalXRole] = "logicalX";
    roles[LogicalYRole] = "logicalY";
    roles[LogicalWidthRole] = "logicalWidth";
    roles[LogicalHeightRole] = "logicalHeight";
    roles[OutputScaleRole] = "outputScale";
    roles[OutputTransformRole] = "outputTransform";
    roles[MaxBpcRole] = "maxBpc";
    roles[IsVirtualRole] = "isVirtual";
    roles[IsFocusedRole] = "isFocused";
    roles[OutputRole] = "output";
    return roles;
}

Output *OutputModel::get(int row) const
{
    return row >= 0 && row < m_outputs.count() ? m_outputs[row] : nullptr;
}

Output *OutputModel::findByName(const QString &name) const
{
    for (Output *out : m_outputs) {
        if (out->name() == name)
            return out;
    }
    return nullptr;
}

void OutputModel::setOutputs(const QJsonObject &outputs)
{
    const int oldCount = m_outputs.count();

    // Remove outputs that are gone.
    for (int i = m_outputs.count() - 1; i >= 0; --i) {
        if (!outputs.contains(m_outputs[i]->name())) {
            beginRemoveRows(QModelIndex(), i, i);
            m_outputs.takeAt(i)->deleteLater();
            endRemoveRows();
        }
    }

    // Update existing outputs in place, insert new ones sorted by name.
    // QJsonObject iterates keys in sorted order.
    for (auto it = outputs.begin(); it != outputs.end(); ++it) {
        const QString name = it.key();
        auto pos = std::lower_bound(m_outputs.begin(), m_outputs.end(), name,
                                    [](const Output *o, const QString &n) { return o->name() < n; });
        int row = pos - m_outputs.begin();

        if (pos != m_outputs.end() && (*pos)->name() == name) {
            if ((*pos)->update(it.value().toObject()))
                emit dataChanged(index(row), index(row));
            continue;
        }

        Output *out = new Output(name, this);
        out->update(it.value().toObject());
        out->setFocused(name == m_focusedName);
        beginInsertRows(QModelIndex(), row, row);
        m_outputs.insert(row, out);
        endInsertRows();
    }

    if (m_outputs.count() != oldCount)
        emit countChanged();
}

void OutputModel::setFocusedOutput(const QString &name)
{
    m_focusedName = name;
    for (int i = 0; i < m_outputs.count(); ++i) {
        if (m_outputs[i]->setFocused(m_outputs[i]->name() == name))
            emit dataChanged(index(i), index(i), {IsFocusedRole});
    }
}
