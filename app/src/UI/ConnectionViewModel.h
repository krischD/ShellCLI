// app/src/UI/ConnectionViewModel.h
#pragma once

#include <QObject>
#include <QVariantList>

class ConnectionViewModel : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)
    Q_PROPERTY(bool frameParsingEnabled READ frameParsingEnabled WRITE setFrameParsing NOTIFY frameParsingChanged)
    Q_PROPERTY(QString busType READ busType WRITE setBusType NOTIFY busTypeChanged)
    Q_PROPERTY(QString frameDetectionMode READ frameDetectionMode WRITE setFrameDetectionMode NOTIFY frameDetectionModeChanged)
    Q_PROPERTY(QString connectionError READ connectionError NOTIFY connectionErrorChanged)
    Q_PROPERTY(QVariantList driverProperties READ driverProperties NOTIFY driverPropertiesChanged)
    Q_PROPERTY(QStringList busTypes READ busTypes CONSTANT)
    Q_PROPERTY(QStringList frameDetectionModes READ frameDetectionModes CONSTANT)
    Q_PROPERTY(int connectionState READ connectionState NOTIFY connectionStateChanged)

public:
    enum ConnectionState { Idle, Connecting, Connected, Disconnecting };
    Q_ENUM(ConnectionState)

    explicit ConnectionViewModel(QObject* parent = nullptr);

    bool isConnected() const;
    ConnectionState connectionState() const;
    bool frameParsingEnabled() const;
    QString busType() const;
    QString frameDetectionMode() const;
    QString connectionError() const;
    QVariantList driverProperties() const;
    QStringList busTypes() const { return {"UART", "Network"}; }
    QStringList frameDetectionModes() const { return {"分隔符"}; }

public slots:
    void connectDevice();
    void disconnectDevice();
    void setBusType(const QString& type);
    void setFrameParsing(bool enabled);
    void setFrameDetectionMode(const QString& mode);
    void setDriverProperty(const QString& key, const QVariant& value);

signals:
    void isConnectedChanged();
    void frameParsingChanged();
    void busTypeChanged();
    void frameDetectionModeChanged();
    void connectionErrorChanged();
    void driverPropertiesChanged();
    void connectionStateChanged();
};
