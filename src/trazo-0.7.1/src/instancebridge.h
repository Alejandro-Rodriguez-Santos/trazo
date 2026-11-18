#pragma once
#include <QLocalServer>
#include <QObject>
#include <QVariantMap>
class InstanceBridge : public QObject {
  Q_OBJECT
public:
  explicit InstanceBridge(QObject *parent = nullptr);
  ~InstanceBridge();
  static bool sendToExisting(const QVariantMap &request);
signals:
  void requestReceived(const QVariantMap &request);

private:
  QLocalServer m_server;
  QString m_socketName;
};
