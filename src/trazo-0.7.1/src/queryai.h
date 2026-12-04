#pragma once
#include <QObject>
#include <QProcess>
#include <QVariantMap>

class QueryAi : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(QString error READ error NOTIFY changed)
  Q_PROPERTY(QVariantMap status READ status NOTIFY changed)
public:
  explicit QueryAi(QObject *parent = nullptr);
  ~QueryAi() override;
  bool busy() const { return m_busy; }
  QString error() const { return m_error; }
  QVariantMap status() const { return m_status; }
  Q_INVOKABLE bool command(const QVariantMap &request);
  Q_INVOKABLE void cancel();
signals:
  void changed();
  void delta(const QString &text);
  void completed(const QString &text);
  void notice(const QString &message);
  void failed(const QString &message);
private:
  bool start();
  void receive();
  QProcess m_process;
  QByteArray m_buffer;
  QVariantMap m_status;
  QString m_error;
  bool m_busy = false;
};
