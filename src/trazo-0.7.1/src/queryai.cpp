#include "queryai.h"
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QUrl>

QueryAi::QueryAi(QObject *parent) : QObject(parent) {
  connect(&m_process, &QProcess::readyReadStandardOutput, this, &QueryAi::receive);
  // The helper deliberately emits no diagnostic stderr, which might otherwise
  // expose provider responses. Never forward it to the application log.
  connect(&m_process, &QProcess::readyReadStandardError, this, [this] {
    m_process.readAllStandardError();
  });
  connect(&m_process, &QProcess::finished, this, [this] {
    if (m_busy) {
      m_error = tr("La conexión IA se interrumpió. Puedes volver a intentarlo.");
      emit failed(m_error);
    }
    m_busy = false;
    emit changed();
  });
}
QueryAi::~QueryAi() {
  m_process.kill();
  m_process.waitForFinished(1000);
}
bool QueryAi::start() {
  if (m_process.state() != QProcess::NotRunning)
    return true;
  const auto python = QStandardPaths::findExecutable("python3");
  QFile script(":/queryai.py");
  if (python.isEmpty() || !script.open(QIODevice::ReadOnly)) {
    m_error = tr("No se encontró Python para las conexiones IA.");
    emit changed();
    return false;
  }
  const auto directory = QDir(qEnvironmentVariable("TRAZO_STATE_DIR",
      QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)))
      .absoluteFilePath("ai");
  auto environment = QProcessEnvironment::systemEnvironment();
  // -I ignores Python path/user-site injection; secrets travel only through IPC.
  m_process.setProcessEnvironment(environment);
  m_buffer.clear();
  m_process.start(python, {"-I", "-u", "-c", QString::fromUtf8(script.readAll()), directory});
  if (!m_process.waitForStarted(2000)) {
    m_error = tr("No se pudo iniciar la conexión IA.");
    emit changed();
    return false;
  }
  return true;
}
bool QueryAi::command(const QVariantMap &request) {
  if (m_busy || !start())
    return false;
  m_error.clear();
  m_busy = true;
  emit changed();
  m_process.write(QJsonDocument(QJsonObject::fromVariantMap(request)).toJson(QJsonDocument::Compact) + '\n');
  return true;
}
void QueryAi::cancel() {
  m_busy = false;
  m_process.kill();
  m_process.waitForFinished(1000);
  m_error = tr("Operación cancelada. La respuesta parcial no se ha guardado.");
  emit failed(m_error);
  emit changed();
}
void QueryAi::receive() {
  m_buffer += m_process.readAllStandardOutput();
  qsizetype end;
  while ((end = m_buffer.indexOf('\n')) >= 0) {
    const auto object = QJsonDocument::fromJson(m_buffer.left(end)).object();
    m_buffer.remove(0, end + 1);
    const auto event = object.value("event").toString();
    if (event == "status") {
      m_status = object.toVariantMap();
      emit changed();
    } else if (event == "delta") {
      emit delta(object.value("text").toString());
    } else if (event == "completed") {
      emit completed(object.value("text").toString());
    } else if (event == "notice") {
      emit notice(object.value("message").toString());
    } else if (event == "error") {
      m_error = object.value("message").toString();
      emit failed(m_error);
      emit changed();
    } else if (event == "idle") {
      m_busy = false;
      emit changed();
    } else if (event == "browser") {
      const auto url = QUrl(object.value("url").toString());
      if (url.scheme() == "https" && url.host() == "auth.openai.com" &&
          url.path() == "/api/accounts/authorize") {
        if (!QDesktopServices::openUrl(url)) {
          cancel();
          m_error = tr("No se pudo abrir el navegador del sistema para iniciar sesión.");
          emit changed();
        }
      }
    }
  }
}
