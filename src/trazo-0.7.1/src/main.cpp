#include "backend.h"
#include "queryai.h"
#include "filepicker.h"
#include "instancebridge.h"
#include "pdfcanvas.h"
#include "pdfraster.h"
#include "trackpadinput.h"
#include "pdfpreview.h"
#include "theme.h"
#include "translator.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPdfWriter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>

int main(int argc, char **argv) {
  const QString cmd = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString();
  const bool cli = cmd == "check" || cmd == "render" || cmd == "demo" ||
                   cmd == "skill" || cmd == "--version" || cmd == "--help";
  if (cli) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QPA_PLATFORMTHEME", "generic");
  }
  QGuiApplication app(argc, argv);
  app.setApplicationName("trazo");
  app.setApplicationVersion(QStringLiteral(TRAZO_VERSION));
  app.setDesktopFileName("trazo");
  auto args = app.arguments();
  if (cmd == "--version") {
    QTextStream(stdout) << app.applicationVersion() << "\n";
    return 0;
  }
  if (cmd == "--help") {
    QTextStream(stdout)
        << "trazo [open] FILE.pdf [--new-window | --reuse-instance]\ntrazo "
           "check FILE.pdf --json\ntrazo render FILE.pdf OUTPUT.png "
           "--json\n--forward-search-file SOURCE.tex --forward-search-line "
           "LINE\n";
    return 0;
  }
  if (cmd == "demo") {
    if (args.size() < 3)
      return 1;
    QPdfWriter pdf(args[2]);
    pdf.setResolution(72);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    QPainter p(&pdf);
    p.setPen(QColor("#24416b"));
    p.setFont(QFont("Sans", 28));
    p.drawText(40, 70, "Ideas en movimiento");
    p.setPen(QColor("#59677a"));
    p.setFont(QFont("Sans", 12));
    p.drawText(40, 106, "Un espacio para pensar, escribir y conectar.");
    p.setPen(QPen(QColor("#e3e8ef"), .7));
    for (int y = 160; y < 750; y += 28)
      p.drawLine(40, y, 520, y);
    p.setPen(QColor("#354760"));
    p.setFont(QFont("Sans", 16));
    p.drawText(40, 145, "1. Lo importante empieza con una idea");
    pdf.newPage();
    p.drawText(40, 70, "Una segunda perspectiva");
    p.end();
    QTextStream(stdout) << "{\"ok\":true}\n";
    return 0;
  }
  if (cmd == "skill") {
    if (args.value(2) != "install")
      return 1;
    QString root =
        qEnvironmentVariable("CODEX_HOME", QDir::homePath() + "/.codex") +
        "/skills/trazo";
    QDir().mkpath(root);
    QFile in(":/agent-skill.md"), out(root + "/SKILL.md");
    if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly))
      return 1;
    out.write(in.readAll());
    QTextStream(stdout) << "{\"ok\":true}\n";
    return 0;
  }
  QString documentPath, forwardSource;
  int forwardLine = 0;
  bool reuse = false;
  if (!cli) {
    for (int i = 1; i < args.size(); ++i) {
      const auto argument = args[i];
      if (argument == "open" || argument == "--new-window")
        continue;
      if (argument == "--reuse-instance") {
        reuse = true;
        continue;
      }
      if (argument == "--forward-search-file" && i + 1 < args.size()) {
        forwardSource = args[++i];
        continue;
      }
      if (argument == "--forward-search-line" && i + 1 < args.size()) {
        forwardLine = args[++i].toInt();
        continue;
      }
      if (!argument.startsWith('-') && documentPath.isEmpty())
        documentPath = argument;
    }
    if (!documentPath.isEmpty() && !documentPath.startsWith("file:"))
      documentPath = QFileInfo(documentPath).absoluteFilePath();
  }
  if (documentPath.startsWith("file:"))
    documentPath = QUrl(documentPath).toLocalFile();
  if (!forwardSource.isEmpty())
    forwardSource = QFileInfo(forwardSource).absoluteFilePath();
  QVariantMap launchRequest{
      {"path", documentPath}, {"source", forwardSource}, {"line", forwardLine}};
  if (reuse && InstanceBridge::sendToExisting(launchRequest))
    return 0;
  Backend backend;
  if (cli) {
    bool ok = args.size() > 2 && backend.openFile(args[2]);
    if (ok && cmd == "render")
      ok = args.size() > 3 && backend.renderSync(1.5).save(args[3]);
    QJsonObject result{{"ok", ok},
                       {"pages", backend.pageCount()},
                       {"error", ok ? QString() : backend.status()}};
    QTextStream(ok ? stdout : stderr)
        << QJsonDocument(result).toJson(QJsonDocument::Compact) << '\n';
    return ok ? 0 : 1;
  }
  QQuickStyle::setStyle("Material");
  Translator translator;
  app.installTranslator(&translator);
  Theme theme;
  FilePicker picker;
  qmlRegisterType<TrackpadInput>("Trazo",1,0,"TrackpadInput");
    qmlRegisterType<PdfRaster>("Trazo",1,0,"PdfRaster");
    qmlRegisterType<PdfCanvas>("Trazo", 1, 0, "PdfCanvas");
  qmlRegisterUncreatableType<Backend>("Trazo", 1, 0, "PdfBackend",
                                      "Use the application backend");
  QueryAi queryAi;
  QQmlApplicationEngine engine;
  engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
  QObject::connect(&translator, &Translator::changed, &engine,
                   &QQmlEngine::retranslate);
  engine.rootContext()->setContextProperty("backend", &backend);
  engine.rootContext()->setContextProperty("queryAi", &queryAi);
  engine.rootContext()->setContextProperty("theme", &theme);
  engine.rootContext()->setContextProperty("translator", &translator);
  engine.rootContext()->setContextProperty("picker", &picker);
  engine.load(QUrl("qrc:/Main.qml"));
  if (engine.rootObjects().isEmpty())
    return 1;
  InstanceBridge bridge;
  auto root = engine.rootObjects().first();
  auto receive = [root](const QVariantMap &request) {
    QMetaObject::invokeMethod(root, "receiveLaunchRequest",
                              Q_ARG(QVariant, QVariant(request)));
  };
  QObject::connect(&bridge, &InstanceBridge::requestReceived, root, receive);
  if (!documentPath.isEmpty())
    receive(launchRequest);
  return app.exec();
}
