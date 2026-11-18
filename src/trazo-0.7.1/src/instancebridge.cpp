#include "instancebridge.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QSaveFile>
#include <QStandardPaths>
static QString instanceRecord() {
  return qEnvironmentVariable("TRAZO_STATE_DIR",
                              QStandardPaths::writableLocation(
                                  QStandardPaths::AppDataLocation)) +
         "/latest-instance";
}
InstanceBridge::InstanceBridge(QObject *parent) : QObject(parent) {
  QString runtime = qEnvironmentVariable(
      "TRAZO_RUNTIME_DIR",
      QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation));
  QDir().mkpath(runtime);
  m_socketName =
      runtime + "/trazo-" + QString::number(QCoreApplication::applicationPid());
  m_server.setSocketOptions(QLocalServer::UserAccessOption);
  if (!m_server.listen(m_socketName))
    return;
  QDir().mkpath(QFileInfo(instanceRecord()).absolutePath());
  QSaveFile record(instanceRecord());
  if (record.open(QIODevice::WriteOnly)) {
    record.write(m_socketName.toUtf8());
    record.commit();
  }
  connect(&m_server, &QLocalServer::newConnection, this, [this] {
    while (auto socket = m_server.nextPendingConnection()) {
      connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
        auto buffer =
            socket->property("buffer").toByteArray() + socket->readAll();
        int end = buffer.indexOf('\n');
        if (end < 0) {
          if (buffer.size() > 1024 * 1024)
            socket->disconnectFromServer();
          else
            socket->setProperty("buffer", buffer);
          return;
        }
        QJsonParseError error;
        auto request = QJsonDocument::fromJson(buffer.left(end), &error);
        if (error.error == QJsonParseError::NoError && request.isObject())
          emit requestReceived(request.object().toVariantMap());
        socket->disconnectFromServer();
      });
      connect(socket, &QLocalSocket::disconnected, socket,
              &QObject::deleteLater);
    }
  });
}
InstanceBridge::~InstanceBridge() {
  QFile file(instanceRecord());
  if (file.open(QIODevice::ReadOnly) &&
      QString::fromUtf8(file.readAll()) == m_socketName) {
    file.close();
    file.remove();
  }
}
bool InstanceBridge::sendToExisting(const QVariantMap &request) {
  QFile record(instanceRecord());
  if (!record.open(QIODevice::ReadOnly))
    return false;
  auto name = QString::fromUtf8(record.readAll());
  QLocalSocket socket;
  socket.connectToServer(name);
  if (!socket.waitForConnected(200))
    return false;
  auto bytes = QJsonDocument(QJsonObject::fromVariantMap(request))
                   .toJson(QJsonDocument::Compact) +
               "\n";
  if (socket.write(bytes) != bytes.size())
    return false;
  return socket.bytesToWrite() == 0 || socket.waitForBytesWritten(200);
}
