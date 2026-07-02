// app/src/UI/ConnectionViewModel.cpp
#include "UI/ConnectionViewModel.h"
#include "IO/ConnectionManager.h"

ConnectionViewModel::ConnectionViewModel(QObject* parent) : QObject(parent) {
    auto& mgr = ConnectionManager::instance();
    connect(&mgr, &ConnectionManager::connectedChanged, this, &ConnectionViewModel::isConnectedChanged);
    connect(&mgr, &ConnectionManager::frameParsingChanged, this, &ConnectionViewModel::frameParsingChanged);
    connect(&mgr, &ConnectionManager::busTypeChanged, this, &ConnectionViewModel::busTypeChanged);
    connect(&mgr, &ConnectionManager::connectionErrorChanged, this, &ConnectionViewModel::connectionErrorChanged);
}

bool ConnectionViewModel::isConnected() const {
    return ConnectionManager::instance().isConnected();
}

ConnectionViewModel::ConnectionState ConnectionViewModel::connectionState() const {
    return static_cast<ConnectionState>(ConnectionManager::instance().state());
}

bool ConnectionViewModel::frameParsingEnabled() const {
    return ConnectionManager::instance().frameParsingEnabled();
}

QString ConnectionViewModel::busType() const {
    return ConnectionManager::instance().busType();
}

QString ConnectionViewModel::frameDetectionMode() const {
    return "分隔符";
}

QString ConnectionViewModel::connectionError() const {
    return ConnectionManager::instance().connectionError();
}

QVariantList ConnectionViewModel::driverProperties() const {
    QVariantList list;
    for (const auto& prop : ConnectionManager::instance().driverProperties()) {
        QVariantMap map;
        map["key"] = prop.key;
        map["label"] = prop.label;
        map["type"] = static_cast<int>(prop.type);
        map["value"] = prop.value;
        map["options"] = prop.options;
        list.append(map);
    }
    return list;
}

void ConnectionViewModel::connectDevice() {
    ConnectionManager::instance().connectDevice();
}

void ConnectionViewModel::disconnectDevice() {
    ConnectionManager::instance().disconnectDevice();
}

void ConnectionViewModel::setBusType(const QString& type) {
    ConnectionManager::instance().setBusType(type);
}

void ConnectionViewModel::setFrameParsing(bool enabled) {
    ConnectionManager::instance().setFrameParsing(enabled);
}

void ConnectionViewModel::setFrameDetectionMode(const QString& mode) {
    ConnectionManager::instance().setFrameDetectionMode(mode);
}

void ConnectionViewModel::setDriverProperty(const QString& key, const QVariant& value) {
    ConnectionManager::instance().setDriverProperty(key, value);
    emit driverPropertiesChanged();
}
