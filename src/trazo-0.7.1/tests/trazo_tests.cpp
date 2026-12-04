#include <QtTest>
#include <poppler-qt6.h>
#include <cmath>
#include <algorithm>
#include <QTemporaryDir>
#include <QPdfWriter>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickStyle>
#include <QProcess>
#include <QFile>
#include <QElapsedTimer>
#include <QTabletEvent>
#include <QWheelEvent>
#include <QNativeGestureEvent>
#include <QClipboard>
#include <QPointingDevice>
#include "backend.h"
#include "queryai.h"
#include "instancebridge.h"
#include "pdfpreview.h"
#include "pdfcanvas.h"
#include "pdfraster.h"
#include "trackpadinput.h"
#include "filepicker.h"
#include "theme.h"
#include "translator.h"

static void fixture(const QString &path) {
    QPdfWriter pdf(path); pdf.setResolution(72); pdf.setPageSize(QPageSize(QPageSize::A4));
    QPainter p(&pdf); p.setFont(QFont("Sans",25)); p.setPen(QColor("#24416b")); p.drawText(40,70,"Ideas en movimiento");
    p.setFont(QFont("Sans",12)); p.setPen(QColor("#59677a"));p.drawText(40,106,"Un espacio para pensar, escribir y conectar.");
    p.setPen(QPen(QColor("#e3e8ef"),.7));for(int y=160;y<750;y+=28)p.drawLine(40,y,520,y);
    p.setFont(QFont("Sans",16));p.setPen(QColor("#354760"));p.drawText(40,145,"1. Lo importante empieza con una idea");
    pdf.newPage();p.drawText(40,70,"Segunda página");p.end();
}
// Use MuPDF's single-device renderer as the reference for parallel bands and
// cached scroll regions, including gradients, transparency and image masks.
static QImage serialRaster(const QString &path, int number, double scale) {
    auto ctx = fz_new_context(nullptr, nullptr, FZ_STORE_DEFAULT);
    if (!ctx)
        return {};
    fz_document *doc = nullptr;
    fz_pixmap *pixmap = nullptr;
    QImage image;
    fz_var(doc);
    fz_var(pixmap);
    fz_try(ctx) {
        fz_register_document_handlers(ctx);
        doc = fz_open_document(ctx, QFile::encodeName(path).constData());
        pixmap = fz_new_pixmap_from_page_number(
            ctx, doc, number, fz_scale(scale, scale), fz_device_rgb(ctx), 0);
        image =
            QImage(fz_pixmap_samples(ctx, pixmap), fz_pixmap_width(ctx, pixmap),
                   fz_pixmap_height(ctx, pixmap), fz_pixmap_stride(ctx, pixmap),
                   QImage::Format_RGB888)
                .copy();
    }
    fz_always(ctx) {
        fz_drop_pixmap(ctx, pixmap);
        fz_drop_document(ctx, doc);
    }
    fz_catch(ctx) { qWarning("Reference raster: %s", fz_caught_message(ctx)); }
    fz_drop_context(ctx);
    return image;
}
static void todoFixture(const QString &path) {
            QPdfWriter pdf(path);
            pdf.setResolution(72);
            pdf.setPageSize(QPageSize(QPageSize::A4));
            QPainter painter(&pdf);
            painter.setFont(QFont("Sans",14));
            painter.drawText(40,90,"See Figure 2 here. needle first");
            pdf.newPage();
            painter.drawRect(120,90,300,180);
            painter.drawLine(120,90,420,270);
            painter.drawText(160,300,"Figure 2. A small diagram");
            painter.drawText(40,500,"needle second");
}
static QByteArray read(const QString &path) {QFile f(path);if(!f.open(QIODevice::ReadOnly))return {};return f.readAll();}
class ScopedStateDir {
public:
    explicit ScopedStateDir(const QString &directory) {
        qputenv("TRAZO_STATE_DIR", directory.toUtf8());
    }
    ~ScopedStateDir() { qputenv("TRAZO_STATE_DIR", previous); }
private:
    const QByteArray previous = qgetenv("TRAZO_STATE_DIR");
};
static QQuickItem *visualChild(QQuickItem *parent,const QString &name) {
    if(parent->objectName()==name)return parent;
    for(auto child:parent->childItems())if(auto found=visualChild(child,name))return found;
    return nullptr;
}
static PdfCanvas *pageCanvas(QQuickItem *parent,int page) {
    if(auto canvas=qobject_cast<PdfCanvas*>(parent))if(canvas->property("pageIndex").toInt()==page)return canvas;
    for(auto child:parent->childItems())if(auto found=pageCanvas(child,page))return found;
    return nullptr;
}
class Tests:public QObject {
    Q_OBJECT
private slots:
    void queryPresentationMarkdown() {
        Backend backend;
        const auto html = backend.renderQueryResponse(
            "# Título\n\n**negrita** y *cursiva* con $x^2$\n\n- Uno\n- Dos\n\n"
            "```cpp\n$x$ <tag>\n```\n\n"
            "![remota](https://example.invalid/secret.png) [enlace](file:///etc/passwd)\n"
            "<script>alert(1)</script>", 320);
        QVERIFY(html.contains("<h1"));
        QVERIFY(html.contains("font-weight:700"));
        QVERIFY(html.contains("font-style:italic"));
        QVERIFY(html.contains("<ul"));
        QCOMPARE(html.count("<img "), 1);
        QVERIFY(html.contains("$x$ &lt;tag&gt;"));
        QVERIFY(!html.contains("href="));
        QVERIFY(!html.contains("<script>"));
    }

    void queryMathRendering() {
        Backend backend;
        const QString body = R"(Inline $\frac{a_1}{\sqrt{b}}$ and \(x^2\).
$$\sum_{i=1}^{n}i=\frac{n(n+1)}{2}$$
\[\begin{pmatrix}1&2\\3&4\end{pmatrix}\]
<script>unsafe</script>)";
        const auto html = backend.renderQueryResponse(body, 280);
        QCOMPARE(html.count("<img "), 4);
        QVERIFY(html.contains("&lt;script&gt;unsafe&lt;/script&gt;"));
        QVERIFY(html.contains("<br><img"));
        const QRegularExpression images("src=\"data:image/png;base64,([^\"]+)\"");
        auto matches = images.globalMatch(html);
        while (matches.hasNext()) {
            const auto png = QByteArray::fromBase64(matches.next().captured(1).toLatin1());
            const auto image = QImage::fromData(png, "PNG");
            QVERIFY(!image.isNull());
            QVERIFY(image.width() <= 560);
            QVERIFY(image.height() > 10);
            int opaque = 0;
            for (int y = 0; y < image.height(); ++y)
                for (int x = 0; x < image.width(); ++x)
                    opaque += image.pixelColor(x, y).alpha() > 0;
            QVERIFY(opaque > 20);
        }
        QCOMPARE(backend.renderQueryResponse(body, 280), html);
        QVERIFY(backend.renderQueryResponse(R"(Unclosed $x and `\(code\)` and \$5)").contains("Unclosed $x"));
        QVERIFY(!backend.renderQueryResponse(R"($\unknowncommand{x}$)").contains("<img"));

        // Qt Quick must load the embedded image, not just produce an HTML tag.
        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData("import QtQuick; Text { width: 300; textFormat: Text.RichText; color: 'white'; font.pixelSize: 14 }", QUrl());
        QScopedPointer<QObject> object(component.create());
        QVERIFY2(object, qPrintable(component.errorString()));
        auto *item = qobject_cast<QQuickItem *>(object.data());
        QVERIFY(item);
        QQuickWindow window;
        window.resize(320, 220);
        window.setColor(Qt::black);
        item->setParentItem(window.contentItem());
        item->setProperty("text", backend.renderQueryResponse(R"($$\frac{a}{b}$$)", 280));
        window.show();
        QTest::qWait(80);
        const auto shot = window.grabWindow();
        QVERIFY(!shot.isNull());
        int visiblePixels = 0;
        for (int y = 0; y < shot.height(); ++y)
            for (int x = 0; x < shot.width(); ++x)
                visiblePixels += shot.pixelColor(x, y).red() > 120;
        QVERIFY(visiblePixels > 20);
    }

    void renameQueryHistory() {
        QTemporaryDir tmp;
        const ScopedStateDir state(tmp.path());
        QString firstId, secondId;
        {
            Backend backend;
            firstId = backend.newQueryChat();
            secondId = backend.newQueryChat();
            QVERIFY(backend.saveQueryDraft(firstId, "Borrador intacto", {}));
            QVERIFY(backend.renameQueryChat(firstId, "  Álgebra y energía  "));
            QVERIFY(!backend.renameQueryChat(firstId, "   "));
            QVERIFY(!backend.renameQueryChat(firstId, QString(161, 'x')));
            QVERIFY(!backend.renameQueryChat("missing", "Nombre"));
            QVERIFY(backend.appendQueryTurn(firstId, "Pregunta", "Respuesta", {}));
        }
        Backend reopened;
        const auto history = reopened.queryHistory();
        QCOMPARE(history.value("activeId").toString(), secondId);
        for (const auto &item : history.value("chats").toList()) {
            const auto chat = item.toMap();
            if (chat.value("id").toString() == firstId) {
                QCOMPARE(chat.value("title").toString(), "Álgebra y energía");
                QCOMPARE(chat.value("messages").toList().size(), 2);
            }
        }
    }

    void persistentQueryHistory() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const ScopedStateDir state(tmp.path());
        const auto firstPdf = tmp.filePath("first.pdf");
        const auto secondPdf = tmp.filePath("second.pdf");
        fixture(firstPdf);
        fixture(secondPdf);
        QString firstId, secondId;
        const QVariantList attachments{
            QVariantMap{{"kind", "text"}, {"page", 1}, {"text", "Una cita"},
                        {"documentPath", firstPdf}, {"documentName", "first.pdf"},
                        {"quads", QVariantList{QVariantMap{{"topLeft", QPointF(.2, .4)}}}}},
            QVariantMap{{"kind", "page"}, {"page", 0},
                        {"documentPath", secondPdf}, {"documentName", "second.pdf"},
                        {"bounds", QRectF(0, 0, 1, 1)},
                        {"image", "data:image/png;base64,iVBORw0KGgo="}}};
        {
            Backend first, second;
            QVERIFY(first.openFile(firstPdf));
            firstId = first.newQueryChat();
            QVERIFY(!firstId.isEmpty());
            QVERIFY(first.openFile(secondPdf));
            QCOMPARE(first.queryHistory().value("activeId").toString(), firstId);
            QVERIFY(first.saveQueryDraft(firstId, "Un borrador", attachments));
            QVERIFY(second.openFile(secondPdf));
            secondId = second.newQueryChat();
            QVERIFY(!secondId.isEmpty());
            QVERIFY(second.saveQueryDraft(secondId, "Otro borrador", {}));
            QVERIFY(first.appendQueryTurn(firstId, "¿Qué significa?", "Respuesta", attachments));
            QCOMPARE(first.queryHistory().value("activeId").toString(), secondId);
            QVERIFY(first.activateQueryChat(firstId));
            QVERIFY(first.saveQueryDraft(firstId, "Continuación", attachments));
            QVERIFY(first.saveQueryProfile("Proveedor local", "Modelo local"));
        }
        Backend reopened;
        QVERIFY(reopened.openFile(firstPdf));
        const auto history = reopened.queryHistory();
        QCOMPARE(history.value("activeId").toString(), firstId);
        QMap<QString, QVariantMap> chats;
        for (const auto &item : history.value("chats").toList()) {
            const auto chat = item.toMap();
            chats[chat.value("id").toString()] = chat;
        }
        const auto restored = chats.value(firstId).value("attachments").toList();
        QCOMPARE(restored.size(), attachments.size());
        QCOMPARE(restored.first(), attachments.first());
        auto restoredPage = restored.last().toMap();
        const auto imageUrl = QUrl(restoredPage.take("image").toString());
        QVERIFY(imageUrl.isLocalFile());
        QCOMPARE(read(imageUrl.toLocalFile()), QByteArray::fromBase64("iVBORw0KGgo="));
        auto originalPage = attachments.last().toMap();
        originalPage.remove("image");
        QCOMPARE(restoredPage, originalPage);
        QCOMPARE(chats.value(firstId).value("prompt").toString(), "Continuación");
        QCOMPARE(chats.value(secondId).value("prompt").toString(), "Otro borrador");
        const auto turns = chats.value(firstId).value("messages").toList();
        QCOMPARE(turns.size(), 2);
        QCOMPARE(turns.first().toMap().value("attachments").toList(), restored);
        QCOMPARE(turns.last().toMap().value("body").toString(), "Respuesta");
        QVERIFY(reopened.saveQueryDraft(firstId, "Prueba", restored));
        const auto savedFiles = QDir(tmp.filePath("query")).entryList(
            QStringList{"*.png"}, QDir::Files);
        QCOMPARE(savedFiles.size(), 1);
        QVERIFY(!(QFileInfo(imageUrl.toLocalFile()).permissions() &
                   (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
        QCOMPARE(reopened.queryProfile().value("model").toString(), "Modelo local");
        QVERIFY(reopened.queryHistoryError().isEmpty());
        QVERIFY(!read(tmp.filePath("reader.json")).contains("iVBORw0KGgo"));
    }

    void corruptQueryHistoryPreserved() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const ScopedStateDir state(tmp.path());
        QVERIFY(QDir(tmp.path()).mkdir("query"));
        const auto path = tmp.filePath("query/history.dat");
        const QByteArray invalid("invalid data");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(invalid), invalid.size());
        file.close();
        Backend backend;
        QVERIFY(backend.queryHistory().isEmpty());
        QVERIFY(!backend.queryHistoryError().isEmpty());
        QVERIFY(backend.newQueryChat().isEmpty());
        QCOMPARE(read(path), invalid);
    }

    void queryAiPrivateProcessAndConsent() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const ScopedStateDir state(tmp.path());
        QueryAi ai;
        QVERIFY(ai.command({{"action", "status"}}));
        QTRY_VERIFY_WITH_TIMEOUT(!ai.busy(), 5000);
        QVERIFY2(ai.error().isEmpty(), qPrintable(ai.error()));
        QVERIFY(!ai.status().value("openai").toBool());
        QVERIFY(!ai.status().value("gemini").toBool());
        QFile credentials(tmp.filePath("ai/credentials.json"));
        QVERIFY(credentials.exists());
        QCOMPARE(credentials.permissions() & (QFileDevice::ReadGroup | QFileDevice::WriteGroup |
                 QFileDevice::ReadOther | QFileDevice::WriteOther), QFileDevice::Permissions{});
        Theme theme(tmp.path());
        Translator translator(tmp.filePath("language"));
        FilePicker picker;
        Backend backend;
        QVERIFY(backend.saveQueryProfile("OpenAI", "unavailable-test-model"));
        QQmlApplicationEngine engine;
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("queryAi", &ai);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        auto *chat = window->findChild<QObject *>("floatingQueryChat");
        QVERIFY(chat);
        QVERIFY(QMetaObject::invokeMethod(chat, "open"));
        QTRY_VERIFY(chat->property("opened").toBool());
        QTRY_VERIFY(!ai.busy());
        auto *question = visualChild(window->contentItem(), "queryQuestion");
        QVERIFY(question);
        QVERIFY(question->setProperty("text", "Una pregunta sin permiso"));
        QVERIFY(QMetaObject::invokeMethod(chat, "sendQuestion"));
        QCOMPARE(chat->property("panel").toString(), "connections");
        QVERIFY(!ai.busy());
        const auto history = backend.queryHistory();
        const auto chats = history.value("chats").toList();
        QCOMPARE(chats.size(), 1);
        QVERIFY(chats.first().toMap().value("messages").toList().isEmpty());
        auto *key = visualChild(window->contentItem(), "queryGeminiKey");
        QVERIFY(key);
        QVERIFY(key->setProperty("text", "dummy-secret-not-a-key"));
        QVERIFY(QMetaObject::invokeMethod(chat, "close"));
        QTRY_VERIFY(!chat->property("opened").toBool());
        QTRY_VERIFY(key->property("text").toString().isEmpty());
        QVERIFY(credentials.open(QIODevice::ReadOnly));
        QVERIFY(!credentials.readAll().contains("dummy-secret"));
        QVERIFY(!QJsonDocument::fromVariant(backend.queryHistory()).toJson().contains("dummy-secret"));
    }

    void queryPresentationSelection() {
        QTemporaryDir tmp;
        const ScopedStateDir state(tmp.path());
        Backend backend;
        const auto id = backend.newQueryChat();
        const QString response = QStringLiteral("**Respuesta** seleccionable $$\\frac{%1}{b}$$")
                                     .arg(QString("a+").repeated(80) + "a");
        QVERIFY(backend.appendQueryTurn(id, "Pregunta", response, {}));
        Theme theme(tmp.path());
        Translator translator(tmp.filePath("language"));
        FilePicker picker;
        QQmlApplicationEngine engine;
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        window->resize(1200, 1000);
        auto *chat = window->findChild<QObject *>("floatingQueryChat");
        QVERIFY(chat);
        chat->setProperty("preferredHeight", 940);
        QVERIFY(QMetaObject::invokeMethod(chat, "open"));
        QTRY_VERIFY(chat->property("opened").toBool());
        auto *content = window->contentItem();
        QTRY_VERIFY(visualChild(content, "queryMessageBody"));
        auto *body = visualChild(content, "queryMessageBody");
        QVERIFY(body->property("readOnly").toBool());
        QVERIFY(body->property("selectByMouse").toBool());
        QVERIFY(QMetaObject::invokeMethod(body, "selectAll"));
        QVERIFY(!body->property("selectedText").toString().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(body, "copy"));
        QVERIFY(!QGuiApplication::clipboard()->text().isEmpty());
        auto *question = visualChild(content, "queryQuestion");
        question->setProperty("text", "Mi borrador");
        QVERIFY(QMetaObject::invokeMethod(chat, "quoteSelection", Q_ARG(QVariant, "Una cita")));
        QVERIFY(question->property("text").toString().contains("> Una cita"));
        QVERIFY(question->property("text").toString().contains("Mi borrador"));
        QTRY_VERIFY(visualChild(content, "queryCopyMessage1"));
        auto *copy = visualChild(content, "queryCopyMessage1");
        QVERIFY(QMetaObject::invokeMethod(copy, "clicked"));
        QCOMPARE(QGuiApplication::clipboard()->text(), response);
        QTRY_VERIFY(visualChild(content, "queryRegenerateResponse1"));
        body = visualChild(copy->parentItem()->parentItem(), "queryMessageBody");
        QVERIFY(body);
        // Native wrapping continues during a resize, but expensive rich text
        // generation must wait for release even across many distinct widths.
        auto *handle = visualChild(content, "queryResizeHandle");
        QVERIFY(handle);
        const auto grip = handle->mapToScene(handle->boundingRect().center()).toPoint();
        const auto oldWidth = body->width();
        const auto oldRenderWidth = body->property("renderWidth").toDouble();
        QSignalSpy rendered(body, SIGNAL(textChanged()));
        QTest::mousePress(window, Qt::LeftButton, {}, grip);
        for (int step = 1; step <= 8; ++step) {
            QTest::mouseMove(window, grip - QPoint(step * 8, step * 2));
            QTest::qWait(20);
        }
        QVERIFY(body->width() > oldWidth + 30);
        QCOMPARE(body->property("renderWidth").toDouble(), oldRenderWidth);
        QCOMPARE(rendered.count(), 0);
        QTest::mouseRelease(window, Qt::LeftButton, {}, grip - QPoint(64, 16));
        QTRY_VERIFY(body->property("renderWidth").toDouble() > oldRenderWidth + 30);
        QTRY_VERIFY(rendered.count() > 0);
        QImage captureImage(1200, 280, QImage::Format_RGB32);
        captureImage.fill(Qt::blue);
        const auto capturePath = tmp.filePath("capture.png");
        QVERIFY(captureImage.save(capturePath));
        QVariantMap selection{{"kind", "region"}, {"page", 0},
                              {"image", QUrl::fromLocalFile(capturePath).toString()}};
        QVERIFY(QMetaObject::invokeMethod(chat, "openSelection", Q_ARG(QVariant, selection)));
        QTRY_VERIFY(visualChild(content, "queryContextImage"));
        QTest::qWait(100);
        auto *panelScroll = visualChild(content, "queryPanelScroll");
        QVERIFY(panelScroll);
        panelScroll->setProperty("contentY", qMax(0., panelScroll->property("contentHeight").toDouble() - panelScroll->height()));
        QTest::qWait(30);
        auto *capture = visualChild(content, "queryContextImage");
        QTRY_VERIFY(capture->width() > 350);
        QVERIFY(qAbs(capture->height() / capture->width() - 280. / 1200.) < .01);
        QVERIFY(capture->parentItem()->height() - capture->height() < 65);
        QCOMPARE(capture->property("fillMode").toInt(), 1); // PreserveAspectFit
        QTest::mouseClick(window, Qt::LeftButton, {}, capture->mapToScene(capture->boundingRect().center()).toPoint());
        auto *preview = chat->findChild<QObject *>("queryImagePreview");
        QVERIFY(preview);
        QTRY_VERIFY(preview->property("opened").toBool());
        QVERIFY(preview->property("width").toDouble() > 800);
    }

    void floatingQueryChatControls() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const ScopedStateDir state(tmp.path());
        Theme theme(tmp.path());
        Translator translator(tmp.filePath("language"));
        FilePicker picker;
        Backend backend;
        QQmlApplicationEngine engine;
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1000, 820);
        auto *const content = window->contentItem();
        auto *chat = window->findChild<QObject *>("floatingQueryChat");
        QVERIFY(chat);
        QVERIFY(QMetaObject::invokeMethod(chat, "open"));
        QTRY_VERIFY(chat->property("opened").toBool());

        const auto click = [&](const QString &name) {
            QTest::qWait(30);
            auto *item = visualChild(content, name);
            if (!item || !item->isVisible() || !item->isEnabled() ||
                item->width() <= 0 || item->height() <= 0)
                return false;
            QTest::mouseClick(window, Qt::LeftButton, {},
                              item->mapToScene(item->boundingRect().center()).toPoint());
            return true;
        };
        const auto addProfile = [&](const QString &provider, const QString &model) {
            QTRY_COMPARE(chat->property("panel").toString(), "setup");
            QVERIFY(click("addQueryProvider"));
            QTRY_COMPARE(chat->property("panel").toString(), "profile");
            QVERIFY(visualChild(content, "queryProviderName")->setProperty("text", provider));
            QVERIFY(visualChild(content, "queryProviderModel")->setProperty("text", model));
            QVERIFY(click("saveQueryProvider"));
            QTRY_COMPARE(chat->property("panel").toString(), "");
            QCOMPARE(backend.queryProfile().value("model").toString(), model);
        };
        auto *menu = chat->findChild<QObject *>("queryModelMenu");
        QVERIFY(menu);
        QVERIFY(click("queryModelSelector"));
        QVERIFY(!menu->property("visible").toBool());
        addProfile("Proveedora A", "Modelo A");
        if (QTest::currentTestFailed())
            return;

        QVERIFY(click("queryModelSelector"));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(click("queryProviderSetup"));
        addProfile("Proveedora B", "Modelo B");
        if (QTest::currentTestFailed())
            return;
        QVERIFY(click("queryModelSelector"));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(click("queryModelOption0"));
        QCOMPARE(backend.queryProfile().value("model").toString(), "Modelo A");
        Backend reopened;
        QCOMPARE(reopened.queryProfile().value("provider").toString(), "Proveedora A");
        QCOMPARE(reopened.queryProfiles().size(), 2);
        QVERIFY(click("queryModelSelector"));
        QTRY_VERIFY(menu->property("opened").toBool());
        QVERIFY(click("queryLocalModel"));
        QVERIFY(reopened.queryProfile().isEmpty());
        QCOMPARE(reopened.queryProfiles().size(), 2);

        auto *handle = visualChild(content, "queryResizeHandle");
        QVERIFY(handle);
        const auto start = handle->mapToScene(handle->boundingRect().center()).toPoint();
        const auto oldWidth = chat->property("width").toDouble();
        const auto oldHeight = chat->property("height").toDouble();
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, start - QPoint(35, 30));
        QTest::mouseMove(window, start - QPoint(90, 70));
        QTest::mouseRelease(window, Qt::LeftButton, {}, start - QPoint(90, 70));
        QTRY_VERIFY(chat->property("width").toDouble() > oldWidth);
        QTRY_VERIFY(chat->property("height").toDouble() > oldHeight);

        auto *question = visualChild(content, "queryQuestion");
        auto *conversation = chat->findChild<QObject *>("queryConversation");
        QVERIFY(question);
        QVERIFY(conversation);
        QVERIFY(question->setProperty("text", "Primera pregunta"));
        QVERIFY(click("sendQueryQuestion"));
        QTRY_COMPARE(conversation->property("count").toInt(), 2);
        const auto firstChat = chat->property("activeChatId").toString();
        QVERIFY(!firstChat.isEmpty());
        QVERIFY(click("newQueryChat"));
        QTRY_COMPARE(conversation->property("count").toInt(), 0);
        QVERIFY(chat->property("activeChatId").toString() != firstChat);
        QVERIFY(click("openQueryHistory"));
        QTRY_COMPARE(chat->property("panel").toString(), "history");
        const auto *list = visualChild(content, "queryHistoryList");
        QVERIFY(list);
        QTRY_COMPARE(list->property("count").toInt(), 2);
        int firstIndex = -1;
        for (int index = 0; index < 2; ++index) {
            const auto *entry = visualChild(content, QString("queryHistoryEntry%1").arg(index));
            QVERIFY(entry);
            if (entry->property("text").toString() == "Primera pregunta")
                firstIndex = index;
        }
        QVERIFY(firstIndex >= 0);
        QVERIFY(click(QString("queryRenameChat%1").arg(firstIndex)));
        auto *renameDialog = chat->findChild<QObject *>("queryRenameDialog");
        QVERIFY(renameDialog);
        QTRY_VERIFY(renameDialog->property("opened").toBool());
        auto *renameTitle = visualChild(content, "queryRenameTitle");
        QVERIFY(renameTitle);
        renameTitle->setProperty("text", "Conversación renombrada");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!renameDialog->property("visible").toBool());
        Backend reopenedHistory;
        const auto renamed = reopenedHistory.queryHistory().value("chats").toList().first().toMap();
        QCOMPARE(renamed.value("id").toString(), firstChat);
        QCOMPARE(renamed.value("title").toString(), "Conversación renombrada");
        QTRY_COMPARE(visualChild(content, "queryHistoryEntry0")->property("text").toString(), "Conversación renombrada");
        QVERIFY(click("queryHistoryEntry0"));
        QTRY_COMPARE(chat->property("activeChatId").toString(), firstChat);
        QCOMPARE(conversation->property("count").toInt(), 2);

        // Moving the title moves the panel without resizing it or consuming a button click.
        auto *header = visualChild(content, "queryDragHeader");
        QVERIFY(header);
        const auto dragStart = header->mapToScene(header->boundingRect().center()).toPoint();
        const QPointF previousPosition(chat->property("x").toDouble(), chat->property("y").toDouble());
        const auto previousSize = QSizeF(chat->property("width").toDouble(), chat->property("height").toDouble());
        QTest::mousePress(window, Qt::LeftButton, {}, dragStart);
        QTest::mouseMove(window, dragStart - QPoint(20, 20));
        QTest::mouseMove(window, dragStart - QPoint(100, 70));
        QTest::mouseRelease(window, Qt::LeftButton, {}, dragStart - QPoint(100, 70));
        QTRY_VERIFY(chat->property("x").toDouble() < previousPosition.x());
        QTRY_VERIFY(chat->property("y").toDouble() < previousPosition.y());
        QCOMPARE(QSizeF(chat->property("width").toDouble(), chat->property("height").toDouble()), previousSize);
        QVERIFY(click("openQueryHistory"));
        QTRY_COMPARE(chat->property("panel").toString(), "history");
        QVERIFY(click("openQueryHistory"));
        QTRY_COMPARE(chat->property("panel").toString(), "");

        // Narrow, short panels reflow and scroll instead of overlapping or clipping controls.
        chat->setProperty("preferredWidth", 320);
        chat->setProperty("preferredHeight", 360);
        QTRY_VERIFY(chat->property("narrow").toBool());
        QTest::qWait(100);
        auto *send = visualChild(content, "sendQueryQuestion");
        auto *add = visualChild(content, "queryAddArea");
        auto *firstSuggestion = visualChild(content, "querySuggestion0");
        auto *secondSuggestion = visualChild(content, "querySuggestion1");
        QVERIFY(send && add && firstSuggestion && secondSuggestion);
        QVERIFY(send->height() >= 40);
        QVERIFY(question->width() > 240);
        QVERIFY(send->mapToScene(QPointF()).y() >= question->mapToScene(QPointF(0, question->height())).y());
        QVERIFY(secondSuggestion->mapToScene(QPointF()).y() >=
                firstSuggestion->mapToScene(QPointF(0, firstSuggestion->height())).y());
        auto *scroll = visualChild(content, "queryPanelScroll");
        QVERIFY(scroll);
        QVERIFY(scroll->property("contentHeight").toDouble() > scroll->height());
        const auto wheelPoint = header->mapToScene(header->boundingRect().center());
        QWheelEvent panelWheel(wheelPoint, wheelPoint, {}, {0, -960}, Qt::NoButton,
                               Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &panelWheel);
        QTRY_VERIFY(scroll->property("contentY").toDouble() > 0);
        scroll->setProperty("contentY", scroll->property("contentHeight").toDouble() - scroll->height());
        QTest::qWait(100);
        QVERIFY(question->setProperty("text", "Pregunta en panel pequeño"));
        QVERIFY(click("sendQueryQuestion"));
        QTRY_COMPARE(conversation->property("count").toInt(), 4);
        window->resize(830, 580);
        QTest::qWait(100);
        QVERIFY(chat->property("x").toDouble() >= 16);
        QVERIFY(chat->property("y").toDouble() >= 16);
        QVERIFY(chat->property("x").toDouble() + chat->property("width").toDouble() <= window->width() - 16);
        QVERIFY(chat->property("y").toDouble() + chat->property("height").toDouble() <= window->height() - 16);

        chat->setProperty("preferredWidth", 476);
        chat->setProperty("preferredHeight", 558);
        window->resize(1000, 820);
        for (int i = 0; i < 8; ++i) {
            question->setProperty("text", QString("Pregunta %1 para desplazar el historial").arg(i));
            QVERIFY(QMetaObject::invokeMethod(chat, "sendQuestion"));
        }
        auto *messageList = visualChild(content, "queryMessages");
        QVERIFY(messageList);
        QTRY_VERIFY(messageList->property("contentY").toDouble() > 0);
        const auto previousScroll = messageList->property("contentY").toDouble();
        const auto messagePoint = messageList->mapToScene(messageList->boundingRect().center());
        QWheelEvent messageWheel(messagePoint, messagePoint, {}, {0, 480}, Qt::NoButton,
                                 Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &messageWheel);
        QTRY_VERIFY(messageList->property("contentY").toDouble() < previousScroll);
    }

    void regenerateLastQueryResponse() {
        QTemporaryDir tmp;
        const ScopedStateDir state(tmp.path());
        Backend backend;
        const auto id = backend.newQueryChat();
        const QVariantList attachments{QVariantMap{{"kind", "text"}, {"text", "Context"}, {"page", 2}}};
        QVERIFY(backend.appendQueryTurn(id, "Question", "Old", attachments));
        QVERIFY(backend.saveQueryDraft(id, "Draft", attachments));
        QVERIFY(!backend.replaceQueryResponse(id, 0, "Invalid"));
        QVERIFY(backend.replaceQueryResponse(id, 1, "New"));
        Backend reopened;
        auto chat = reopened.queryHistory()["chats"].toList().first().toMap();
        auto messages = chat["messages"].toList();
        QCOMPARE(messages.size(), 2);
        QCOMPARE(messages[0].toMap()["body"].toString(), QString("Question"));
        QCOMPARE(messages[0].toMap()["attachments"].toList(), attachments);
        QCOMPARE(messages[1].toMap()["body"].toString(), QString("New"));
        QCOMPARE(chat["prompt"].toString(), QString("Draft"));
        QCOMPARE(chat["attachments"].toList(), attachments);
        QVERIFY(backend.appendQueryTurn(id, "Follow-up", "Answer", {}));
        QVERIFY(!backend.replaceQueryResponse(id, 1, "Must not overwrite"));
        messages = backend.queryHistory()["chats"].toList().first().toMap()["messages"].toList();
        QCOMPARE(messages[1].toMap()["body"].toString(), QString("New"));
    }

    void floatingQueryChatFollowsGrowingAnswer() {
        QTemporaryDir tmp;
        const ScopedStateDir state(tmp.path());
        Theme theme(tmp.path());
        Translator translator(tmp.filePath("language"));
        FilePicker picker;
        Backend backend;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(1000, 820);
        auto *chat = window->findChild<QObject *>("floatingQueryChat");
        QVERIFY(chat);
        QVERIFY(QMetaObject::invokeMethod(chat, "open"));
        QTRY_VERIFY(chat->property("opened").toBool());
        auto *list = visualChild(window->contentItem(), "queryMessages");
        QVERIFY(list);
        QVariantList entries;
        auto update = [&](int lines) {
            entries = {QVariantMap{{"authorIsUser", false},
                {"body", QString("A growing answer with wrapped text.\n").repeated(lines)},
                {"attachments", QVariantList{}}}};
            if (list->property("count").toInt() == 0) {
                list->setProperty("model", entries);
                chat->setProperty("streamingIndex", 0);
            }
            chat->setProperty("streamingBody", QString("A growing answer with wrapped text.\n").repeated(lines));
        };
        auto atEnd = [&] {
            return list->property("contentY").toDouble() + list->height()
                >= list->property("originY").toDouble() + list->property("contentHeight").toDouble() - 3;
        };
        update(30);
        QTRY_VERIFY(list->property("contentHeight").toDouble() > list->height());
        QTRY_VERIFY(atEnd());
        update(60); // Grow the property without replacing the model or delegates.
        QTRY_VERIFY(atEnd());
        QCOMPARE(list->property("count").toInt(), 1);
        const QPointF point = list->mapToScene(list->boundingRect().center());
        QWheelEvent up(point, point, {}, {0, 120}, Qt::NoButton,
                       Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &up);
        QTRY_VERIFY(!list->property("followTail").toBool());
        QTRY_VERIFY(!atEnd());
        update(90);
        QTest::qWait(100);
        QVERIFY(!list->property("followTail").toBool());
        QVERIFY(!atEnd());
        QWheelEvent down(point, point, {0, -100000}, {}, Qt::NoButton,
                         Qt::NoModifier, Qt::ScrollUpdate, false);
        QCoreApplication::sendEvent(window, &down);
        QTRY_VERIFY(list->property("followTail").toBool());
        QTRY_VERIFY(atEnd());
        entries.append(QVariantMap{{"authorIsUser", true}, {"body", "Next question"},
                                   {"attachments", QVariantList{}}});
        list->setProperty("model", entries);
        QTRY_VERIFY(atEnd());
    }

    void floatingPdfQuery() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const auto restoreState = qScopeGuard([previous = qgetenv("TRAZO_STATE_DIR")] {
            qputenv("TRAZO_STATE_DIR", previous);
        });
        qputenv("TRAZO_STATE_DIR", tmp.path().toUtf8());
        const auto path = tmp.filePath("query.pdf");
        {
            QPdfWriter pdf(path);
            pdf.setResolution(72);
            pdf.setPageSize(QPageSize(QPageSize::A4));
            pdf.setPageMargins(QMarginsF());
            QPainter painter(&pdf);
            painter.setFont(QFont("Sans", 15));
            painter.drawText(40, 60, "Ideas en movimiento");
            painter.drawText(40, 100, "Una pregunta inicia");
            painter.drawText(40, 120, "otra linea del parrafo.");
            QImage illustration(64, 64, QImage::Format_RGB32);
            illustration.fill(QColor("#278775"));
            painter.drawImage(QRect(80, 160, 120, 100), illustration);
            painter.setFont(QFont("Sans", 20));
            painter.drawText(90, 350, "E = mc²");
            pdf.newPage();
            painter.drawText(40, 70, "Segunda página");
        }

        Theme theme(tmp.path());
        Translator translator(tmp.filePath("language"));
        FilePicker picker;
        Backend backend;
        QQmlApplicationEngine engine;
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(backend.openFile(path));
        const auto pageSize = backend.pageSizeAt(0);
        auto *content = window->contentItem();
        auto *viewport = visualChild(content, "viewport");
        QVERIFY(viewport);
        auto *menu = window->findChild<QObject *>("queryMenu");
        auto *chat = window->findChild<QObject *>("floatingQueryChat");
        QVERIFY(menu);
        QVERIFY(chat);
        auto *menuContent = menu->property("contentItem").value<QQuickItem *>();
        QVERIFY(menuContent);
        QCOMPARE(menuContent->childItems().size(), 4);
        auto *conversation = chat->findChild<QObject *>("queryConversation");
        QVERIFY(conversation);
        const auto isOpen = [](QObject *popup) { return popup->property("opened").toBool(); };
        const auto isClosed = [](QObject *popup) { return !popup->property("visible").toBool(); };
        const auto click = [&](const QString &name) {
            auto *item = visualChild(content, name);
            if (!item || !item->isVisible() || !item->isEnabled())
                return false;
            auto *panelScroll = visualChild(content, "queryPanelScroll");
            if (panelScroll && panelScroll->isAncestorOf(item)) {
                const auto y = panelScroll->mapFromItem(item, item->boundingRect().center()).y();
                if (y < 0 || y >= panelScroll->height()) {
                    const auto wheelPoint = panelScroll->mapToScene(QPointF(panelScroll->width() - 2,
                                                                                   panelScroll->height() / 2));
                    QTest::mouseMove(window, wheelPoint.toPoint());
                    QWheelEvent scroll(wheelPoint, wheelPoint, {}, {0, y < 0 ? 12000 : -12000},
                                       Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
                    QCoreApplication::sendEvent(window, &scroll);
                    QTest::qWait(30);
                    const auto visibleY = panelScroll->mapFromItem(item, item->boundingRect().center()).y();
                    if (visibleY < 0 || visibleY >= panelScroll->height()) return false;
                }
            }
            QTest::mouseClick(window, Qt::LeftButton, {}, item->mapToScene(item->boundingRect().center()).toPoint());
            return true;
        };
        const auto point = [&](QPointF normalized, int page = 0) {
            auto *canvas = pageCanvas(content, page);
            const auto size = canvas->property("pagePixels").toSizeF();
            const auto offset = canvas->property("viewOffset").toPointF();
            return canvas->mapToScene(QPointF(normalized.x() * size.width(),
                                              normalized.y() * size.height()) - offset).toPoint();
        };
        const auto select = [&](const QList<QPoint> &points) {
            QTest::mousePress(window, Qt::LeftButton, {}, points.first());
            for (const auto &position : points)
                QTest::mouseMove(window, position);
            QTest::mouseRelease(window, Qt::LeftButton, {}, points.last());
        };
        const auto wordBounds = [&](const QString &word) {
            return backend.searchText(word).value(0).toMap().value("rects").toList().value(0).toRectF();
        };
        const auto arm = [&](const QString &choice, const QString &mode) {
            QVERIFY(click("queryButton"));
            QTRY_VERIFY(isOpen(menu));
            QCOMPARE(window->property("queryMode").toString(), QString());
            QVERIFY(click(choice));
            QTRY_VERIFY(isClosed(menu));
            QCOMPARE(window->property("queryMode").toString(), mode);
        };
        const auto setZoom = [&](qreal zoom) {
            window->setProperty("zoom", zoom);
            QMetaObject::invokeMethod(viewport, "forceLayout");
            QVERIFY(QMetaObject::invokeMethod(window, "goPage", Q_ARG(QVariant, 0)));
            QTRY_VERIFY(pageCanvas(content, 0));
            QTRY_COMPARE(viewport->property("contentY").toDouble(),
                         viewport->property("originY").toDouble());
        };

        QVERIFY(QMetaObject::invokeMethod(window, "chooseTool", Q_ARG(QVariant, QString("pen"))));
        window->setProperty("inkColor", QColor("#2864dc"));
        window->setProperty("penWidth", 4.5);
        setZoom(.65);
        const auto first = wordBounds("Ideas");
        const auto last = wordBounds("movimiento");
        QVERIFY(!first.isEmpty());
        QVERIFY(!last.isEmpty());
        arm("queryTextChoice", "query_text");
        select({point({first.left() + .005, first.center().y()}),
                point({last.center().x(), last.center().y()})});
        QTRY_VERIFY(isOpen(chat));
        QCOMPARE(chat->property("contextKind").toString(), QString("text"));
        QCOMPARE(chat->property("contextPage").toInt(), 0);
        QCOMPARE(chat->property("contextText").toString(), QString("Ideas en movimiento"));
        QVERIFY(!chat->property("contextQuads").toList().isEmpty());
        QVERIFY(backend.selectedText().isEmpty());
        QCOMPARE(window->property("tool").toString(), QString("pen"));
        QCOMPARE(window->property("inkColor").value<QColor>(), QColor("#2864dc"));
        QCOMPARE(window->property("penWidth").toDouble(), 4.5);

        auto *question = visualChild(content, "queryQuestion");
        QVERIFY(question);
        QTRY_VERIFY(question->hasActiveFocus());
        auto *suggestion = visualChild(content, "querySuggestion0");
        QVERIFY(suggestion);
        QVERIFY(click("querySuggestion0"));
        QCOMPARE(question->property("text"), suggestion->property("text"));
        QCOMPARE(conversation->property("count").toInt(), 0);
        QTest::keyClick(window, Qt::Key_End);
        QTest::keyClick(window, Qt::Key_Question);
        QVERIFY(question->property("text").toString().endsWith('?'));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(conversation->property("count").toInt(), 2);
        const auto originalScroll = viewport->property("contentY").toDouble();
        const auto questionCenter = question->mapToScene(question->boundingRect().center());
        QWheelEvent scrollOverChat(questionCenter, questionCenter, {}, {0, -960}, Qt::NoButton,
                                   Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &scrollOverChat);
        QTest::qWait(250);
        QCOMPARE(viewport->property("contentY").toDouble(), originalScroll);
        QWheelEvent scroll({100, 340}, {100, 340}, {}, {0, -960}, Qt::NoButton,
                           Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(window, &scroll);
        QTRY_COMPARE(backend.page(), 1);
        QCOMPARE(chat->property("contextText").toString(), QString("Ideas en movimiento"));
        QCOMPARE(chat->property("contextPage").toInt(), 0);
        QVERIFY(question->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F);
        QCOMPARE(question->property("text").toString(), QString("f"));
        QVERIFY(click("sendQueryQuestion"));
        QTRY_COMPARE(conversation->property("count").toInt(), 4);
        QVERIFY(click("closeQueryChat"));
        QTRY_VERIFY(isClosed(chat));
        QCOMPARE(conversation->property("count").toInt(), 4);

        QVERIFY(click("queryButton"));
        QTRY_VERIFY(isOpen(menu));
        QVERIFY(click("queryReopenChoice"));
        QTRY_VERIFY(isOpen(chat));
        QTRY_COMPARE(conversation->property("count").toInt(), 4);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isClosed(chat));

        setZoom(.80);
        const auto paragraphStart = wordBounds("Una");
        const auto paragraphEnd = wordBounds("parrafo");
        QVERIFY(!paragraphStart.isEmpty());
        QVERIFY(!paragraphEnd.isEmpty());
        arm("queryTextChoice", "query_text");
        select({point(paragraphStart.center()), point(paragraphEnd.center())});
        QTRY_VERIFY(isOpen(chat));
        const auto paragraph = chat->property("contextText").toString();
        QVERIFY(paragraph.contains("Una pregunta inicia"));
        QVERIFY(paragraph.contains("otra linea del parrafo"));
        QVERIFY(paragraph.contains('\n'));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isClosed(chat));

        arm("queryTextChoice", "query_text");
        QTest::mousePress(window, Qt::LeftButton, {}, point(paragraphStart.center()));
        QTest::mouseMove(window, point(paragraphEnd.center()));
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::mouseRelease(window, Qt::LeftButton, {}, point(paragraphEnd.center()));
        QTRY_COMPARE(window->property("queryMode").toString(), QString());
        QVERIFY(isClosed(chat));
        QVERIFY(backend.selectedText().isEmpty());
        QCOMPARE(window->property("tool").toString(), QString("pen"));

        const auto pdfPoint = [&](qreal x, qreal y) { return point({x / pageSize.width(), y / pageSize.height()}); };
        arm("queryRegionChoice", "query_region");
        QTest::mousePress(window, Qt::LeftButton, {}, pdfPoint(80, 160));
        QTest::mouseMove(window, pdfPoint(200, 160));
        QTest::keyClick(window, Qt::Key_Escape);
        QTest::mouseRelease(window, Qt::LeftButton, {}, pdfPoint(200, 160));
        QTRY_COMPARE(window->property("queryMode").toString(), QString());
        QVERIFY(isClosed(chat));
        QVERIFY(!backend.dirty());

        arm("queryRegionChoice", "query_region");
        select({pdfPoint(200, 260), pdfPoint(80, 160)});
        QTRY_VERIFY(isOpen(chat));
        QCOMPARE(chat->property("contextKind").toString(), QString("region"));
        QCOMPARE(chat->property("contextPage").toInt(), 0);
        const auto thumbnailStatus = [&] {
            const int index = chat->property("attachments").toList().size() - 1;
            const auto name = QString("queryAttachment%1").arg(index);
            auto *card = visualChild(content, name);
            auto *thumbnail = card ? visualChild(card, "queryContextImage") : nullptr;
            return thumbnail && thumbnail->isVisible() ? thumbnail->property("status").toInt() : -1;
        };
        QTRY_COMPARE(thumbnailStatus(), 1); // Image.Ready
        const auto crop = [&] {
            const auto uri = chat->property("contextImage").toUrl();
            if (uri.isLocalFile())
                return QImage(uri.toLocalFile());
            return QImage::fromData(QByteArray::fromBase64(uri.toString().section(',', 1).toLatin1()));
        };
        const auto image = crop();
        QVERIFY(!image.isNull());
        QVERIFY(qAbs(qreal(image.width()) / image.height() - 1.2) < .05);
        QCOMPARE(image.pixelColor(0, 0).alpha(), 255);
        QCOMPARE(image.pixelColor(image.width() - 1, image.height() - 1).alpha(), 255);
        const auto center = image.pixelColor(image.width() / 2, image.height() / 2);
        const QColor illustrationColor("#278775");
        QCOMPARE(center.alpha(), 255);
        QVERIFY(qAbs(center.red() - illustrationColor.red()) <= 2);
        QVERIFY(qAbs(center.green() - illustrationColor.green()) <= 2);
        QVERIFY(qAbs(center.blue() - illustrationColor.blue()) <= 2);
        QVERIFY(click("querySuggestion3"));
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_COMPARE(conversation->property("count").toInt(), 6);
        QCOMPARE(crop(), image);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isClosed(chat));

        setZoom(1.0);
        arm("queryRegionChoice", "query_region");
        select({pdfPoint(85, 324), pdfPoint(185, 357)});
        QTRY_VERIFY(isOpen(chat));
        const auto formula = crop();
        QVERIFY(!formula.isNull());
        bool hasInk = false;
        for (int y = 0; y < formula.height() && !hasInk; ++y)
            for (int x = 0; x < formula.width() && !hasInk; ++x) {
                const auto color = formula.pixelColor(x, y);
                hasInk = color.alpha() > 128 && color.lightness() < 80;
            }
        QVERIFY(hasInk);
        QVERIFY(!backend.dirty());

        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isClosed(chat));
        QVERIFY(QMetaObject::invokeMethod(window, "goPage", Q_ARG(QVariant, 1)));
        QTRY_VERIFY(pageCanvas(content, 1));
        QTRY_COMPARE(backend.page(), 1);
        QVERIFY(click("queryButton"));
        QTRY_VERIFY(isOpen(menu));
        QVERIFY(click("queryPageChoice"));
        QTRY_VERIFY(isOpen(chat));
        QCOMPARE(chat->property("contextPage").toInt(), 1);
        QCOMPARE(chat->property("contextKind").toString(), QString("page"));
        QTRY_COMPARE(thumbnailStatus(), 1);
        const auto entirePage = crop();
        QVERIFY(!entirePage.isNull());
        QVERIFY(qMax(entirePage.width(), entirePage.height()) <= 1200);
        const auto secondSize = backend.pageSizeAt(1);
        QVERIFY(qAbs(qreal(entirePage.width()) / entirePage.height()
                     - secondSize.width() / secondSize.height()) < .01);

        const QString draft = "Borrador entre cartas";
        QTRY_VERIFY(question->hasActiveFocus());
        for (const auto character : draft)
            QTest::keyClick(window, character.toLatin1());
        QCOMPARE(question->property("text").toString(), draft);
        const auto beforeAdd = chat->property("attachments").toList();
        const auto startAdd = [&] {
            // Large attachment cards make the panel scrollable; reach the composer
            // through the same wheel interaction available to the reader.
            auto *panelScroll = visualChild(content, "queryPanelScroll");
            QVERIFY(panelScroll);
            const auto wheelPoint = panelScroll->mapToScene(QPointF(panelScroll->width() / 2, 5));
            QTest::mouseMove(window, wheelPoint.toPoint());
            QWheelEvent scrollComposer(wheelPoint, wheelPoint, {}, {0, -12000}, Qt::NoButton,
                                       Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &scrollComposer);
            auto *addArea = visualChild(content, "queryAddArea");
            QVERIFY(addArea);
            QTRY_VERIFY(panelScroll->mapFromItem(addArea, addArea->boundingRect().center()).y()
                        < panelScroll->height());
            QVERIFY(click("queryAddArea"));
            QTRY_VERIFY(visualChild(content, "queryAddAreaAction"));
            QVERIFY(click("queryAddAreaAction"));
            QTRY_VERIFY(isClosed(chat));
            QTRY_COMPARE(window->property("queryMode").toString(), QString("query_region"));
        };
        startAdd();
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isOpen(chat));
        QCOMPARE(chat->property("attachments").toList(), beforeAdd);
        QCOMPARE(question->property("text").toString(), draft);

        startAdd();
        QVERIFY(QMetaObject::invokeMethod(window, "goPage", Q_ARG(QVariant, 0)));
        QTRY_VERIFY(pageCanvas(content, 0));
        QTRY_COMPARE(backend.page(), 0);
        select({point({.15, .2}), point({.3, .3})});
        QTRY_VERIFY(isOpen(chat));
        QCOMPARE(question->property("text").toString(), draft);
        const auto afterAdd = chat->property("attachments").toList();
        QCOMPARE(afterAdd.size(), beforeAdd.size() + 1);
        const auto lastAttachment = afterAdd.last().toMap();
        QCOMPARE(lastAttachment.value("page").toInt(), 0);
        QCOMPARE(lastAttachment.value("kind").toString(), QString("region"));
        QCOMPARE(lastAttachment.value("documentPath").toString(), path);
        const auto lastCrop = crop();
        QVERIFY(!lastCrop.isNull());
        const auto firstChatId = chat->property("activeChatId").toString();
        QVERIFY(!firstChatId.isEmpty());

        const auto secondPath = tmp.filePath("other.pdf");
        fixture(secondPath);
        QVERIFY(backend.openFile(secondPath));
        QVERIFY(isOpen(chat));
        QCOMPARE(chat->property("contextPage").toInt(), 0);
        QCOMPARE(chat->property("attachments").toList(), afterAdd);
        QCOMPARE(crop(), lastCrop);
        QVERIFY(click("newQueryChat"));
        const auto secondChatId = chat->property("activeChatId").toString();
        QVERIFY(!secondChatId.isEmpty());
        QVERIFY(secondChatId != firstChatId);
        QCOMPARE(conversation->property("count").toInt(), 0);
        QVERIFY(chat->property("attachments").toList().isEmpty());
        QVERIFY(question->property("text").toString().isEmpty());

        QVERIFY(click("openQueryHistory"));
        const auto chats = backend.queryHistory().value("chats").toList();
        QCOMPARE(chats.size(), 2);
        const int firstChatIndex = chats.first().toMap().value("id").toString() == firstChatId ? 0 : 1;
        const auto historyEntry = QString("queryHistoryEntry%1").arg(firstChatIndex);
        QTRY_VERIFY(visualChild(content, historyEntry));
        QVERIFY(click(historyEntry));
        QTRY_COMPARE(chat->property("activeChatId").toString(), firstChatId);
        QCOMPARE(conversation->property("count").toInt(), 6);
        QCOMPARE(question->property("text").toString(), draft);
        QCOMPARE(chat->property("attachments").toList().size(), afterAdd.size());
        QVERIFY(chat->property("contextImage").toUrl().isLocalFile());
        QCOMPARE(crop(), lastCrop);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isClosed(chat));

        QVERIFY(click("queryButton"));
        QTRY_VERIFY(isOpen(menu));
        QVERIFY(click("queryReopenChoice"));
        QTRY_VERIFY(isOpen(chat));
        QCOMPARE(chat->property("activeChatId").toString(), firstChatId);
        QCOMPARE(crop(), lastCrop);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(isClosed(chat));

        arm("queryTextChoice", "query_text");
        QVERIFY(backend.openFile(path));
        QTRY_COMPARE(window->property("queryMode").toString(), QString());
        QCOMPARE(window->property("tool").toString(), QString("pen"));
    }

    void standaloneDesktopDefaults() {
        QTemporaryDir tmp;
        Theme theme(tmp.path());
        QCOMPARE(theme.accent(),QString("#FFD60A"));
        QCOMPARE(theme.radius(),0);
        const auto locale=QLocale();
        const auto direction=QGuiApplication::layoutDirection();
        {
            Translator translator(tmp.filePath("missing-language"));
            QCOMPARE(translator.language(),QLocale::system().bcp47Name().section('-',0,0));
        }
        QLocale::setDefault(locale);
        QGuiApplication::setLayoutDirection(direction);
    }
    void roundTrip() {
        QTemporaryDir tmp; const auto path=tmp.filePath("notes.pdf");fixture(path);
        const auto original=read(path); Backend b;QVERIFY(b.openFile(path));QCOMPARE(b.pageCount(),2);
        b.addInk({{.2,.3},{.3,.4},{.4,.3}},QColor("#2864dc"),2,1);
        b.addText(.2,.5,QString::fromUtf8("Anotación: energía y acción"),Qt::red,16);
        QVERIFY(b.dirty());QCOMPARE(b.marks(0).size(),2);QVERIFY(b.save());QVERIFY(!b.dirty());QVERIFY(read(path)!=original);
        Backend reopened;QVERIFY(reopened.openFile(path));auto marks=reopened.marks(0);QCOMPARE(marks.size(),2);
        QCOMPARE(marks[0].paths[0].size(),3);QVERIFY(QLineF(marks[0].paths[0][1],{.3,.4}).length()<.001);
        QCOMPARE(marks[1].text,QString::fromUtf8("Anotación: energía y acción"));
        auto image=reopened.renderSync(1);QVERIFY(!image.isNull());
        int colored=0;for(int y=240;y<365;y++)for(int x=110;x<250;x++){auto c=image.pixelColor(x,y);if(c.blue()>c.red()+40)++colored;}
        QVERIFY2(colored>100,"The saved ink must be visibly rendered");
        QVERIFY(reopened.save());QCOMPARE(reopened.marks(0).size(),2);
        b.undo();QVERIFY(b.dirty());QCOMPARE(b.marks(0).size(),1);b.redo();QVERIFY(!b.dirty());
    }
    void repeatedSaves() {
        QTemporaryDir tmp; auto path=tmp.filePath("repeat.pdf"); fixture(path);
        Backend b; QVERIFY(b.openFile(path));
        b.addText(.1,.5,QString::fromUtf8("Tildes: áéíóú, ñ y ¿por qué?"),Qt::blue,15);
        for(int i=0;i<12;++i) {
            b.addInk({{.1+i*.02,.2},{.15+i*.02,.3}},Qt::red,2,1);
            QVERIFY(b.save()); QVERIFY(b.save());
            Backend c; QVERIFY(c.openFile(path)); QCOMPARE(c.marks(0).size(),i+2);
        }
        auto external=Poppler::Document::load(path); QVERIFY(external);
        auto annotations=external->page(0)->annotations(); QCOMPARE(annotations.size(),size_t(13));
        QCOMPARE(annotations[0]->subType(),Poppler::Annotation::AText);
        QCOMPARE(annotations[0]->contents(),QString::fromUtf8("Tildes: áéíóú, ñ y ¿por qué?"));
        QVERIFY(!external->page(0)->renderToImage().isNull());
        b.undo(); QCOMPARE(b.marks(0).size(),12); QVERIFY(b.save()); Backend last; QVERIFY(last.openFile(path)); QCOMPARE(last.marks(0).size(),12);b.redo();QVERIFY(b.save());Backend redone;QVERIFY(redone.openFile(path));QCOMPARE(redone.marks(0).size(),13);
    }
    void editEraseUndoAndBranch() {
        QTemporaryDir tmp;auto path=tmp.filePath("test.pdf");fixture(path);Backend b;QVERIFY(b.openFile(path));
        b.addInk({{.1,.1},{.3,.3}},Qt::blue,2,1);b.addText(.3,.5,"old",Qt::black,14);
        auto mark=b.marks(0).last();b.addText(.3,.5,"new",Qt::red,18,mark.id);QCOMPARE(b.marks(0).last().text,QString("new"));
        b.undo();QCOMPARE(b.marks(0).last().text,QString("old"));b.redo();
        b.eraseAt(.2,.2,3);QCOMPARE(b.marks(0).size(),1);b.undo();QCOMPARE(b.marks(0).size(),2);
        QVERIFY(b.save());b.undo();b.addText(.1,.8,"branch",Qt::blue,12);QVERIFY(b.dirty());QVERIFY(!b.canRedo());
        b.setPage(1);b.addInk({{.5,.5}},Qt::red,3,1);QCOMPARE(b.marks(1).size(),1);QVERIFY(b.save());
        Backend c;QVERIFY(c.openFile(path));QCOMPARE(c.marks(1).size(),1);
        c.setPage(1);c.eraseAt(.5,.5,4);QCOMPARE(c.marks(1).size(),0);c.undo();QCOMPARE(c.marks(1).size(),1);
    }
    void safeSaving() {
        QTemporaryDir tmp;auto path=tmp.filePath("test.pdf");fixture(path);Backend b;QVERIFY(b.openFile(path));
        b.addInk({{.2,.3},{.4,.5}},Qt::blue,2,1);auto before=read(path);
        QVERIFY(!b.save(tmp.filePath("missing/fail.pdf")));QCOMPARE(read(path),before);QVERIFY(b.dirty());
        QFile external(path);QVERIFY(external.open(QIODevice::Append));external.write("\n% edited externally\n");external.close();
        auto changed=read(path);QVERIFY(!b.save());QCOMPARE(read(path),changed);QVERIFY(b.dirty());
        auto copy=tmp.filePath("copy.pdf");QVERIFY(b.save(copy));QCOMPARE(read(path),changed);QVERIFY(!b.dirty());
        QVERIFY(!b.openFile(tmp.filePath("missing.pdf")));QCOMPARE(b.path(),copy);
    }
    void rotatedPdf() {
        QTemporaryDir tmp;auto source=tmp.filePath("source.pdf"),rotated=tmp.filePath("rotated.pdf");fixture(source);
        QCOMPARE(QProcess::execute("qpdf",{source,"--rotate=+90:1",rotated}),0);
        Backend b;QVERIFY(b.openFile(rotated));QVERIFY(b.pageSize().width()>b.pageSize().height());
        b.addInk({{.1,.2},{.4,.2}},Qt::red,3,1);b.addText(.2,.5,"Rotated",Qt::blue,16);QVERIFY(b.save());
        Backend c;QVERIFY(c.openFile(rotated));auto m=c.marks(0);QCOMPARE(m.size(),2);
        QVERIFY(QLineF(m[0].paths[0][0],{.1,.2}).length()<.001);
        auto image=c.renderSync(1);int red=0;
        for(int y=int(image.height()*.17);y<int(image.height()*.23);++y)for(int x=int(image.width()*.1);x<int(image.width()*.4);++x){auto p=image.pixelColor(x,y);if(p.red()>p.blue()+80)red++;}
        QVERIFY(red>100);
    }
    void clipboardImageRoundTrip_data() {
        QTest::addColumn<int>("rotation");
        QTest::newRow("portrait") << 0;
        QTest::newRow("landscape") << 90;
    }
    void clipboardImageRoundTrip() {
        QFETCH(int, rotation);
        QTemporaryDir tmp;
        const auto source = tmp.filePath("source.pdf");
        fixture(source);
        auto path = source;
        if (rotation) {
            path = tmp.filePath("rotated.pdf");
            QCOMPARE(QProcess::execute("qpdf", {source, "--rotate=+90:2", path}), 0);
        }
        Backend backend;
        QVERIFY(backend.openFile(path));
        auto clipboard = QGuiApplication::clipboard();
        clipboard->setText("Plain text");
        const auto revision = backend.revision();
        backend.pasteClipboardImage(1, {.5, .5});
        QCOMPARE(backend.revision(), revision);
        QCOMPARE(backend.page(), 0);

        QImage screenshot(4200, 420, QImage::Format_ARGB32_Premultiplied);
        screenshot.fill(Qt::transparent);
        QPainter painter(&screenshot);
        painter.fillRect(0, 0, 1400, 420, Qt::red);
        painter.fillRect(2800, 0, 1400, 420, Qt::blue);
        painter.end();
        clipboard->setImage(screenshot);
        backend.pasteClipboardImage(1, {.95, .6});
        clipboard->clear();
        QCOMPARE(backend.page(), 1);
        QVERIFY(backend.dirty());
        QCOMPARE(backend.marks(0).size(), 0);
        QCOMPARE(backend.marks(1).size(), 1);
        const auto mark = backend.marks(1).first();
        QCOMPARE(mark.kind, PDF_ANNOT_STAMP);
        QVERIFY(mark.flags & PDF_ANNOT_IS_PRINT);
        QVERIFY(QRectF(0, 0, 1, 1).adjusted(-.001, -.001, .001, .001).contains(mark.rect));
        const auto pageSize = backend.pageSize();
        const double aspect = mark.rect.width() * pageSize.width() /
                              (mark.rect.height() * pageSize.height());
        QVERIFY2(qAbs(aspect - 10.) < .01, qPrintable(QString::number(aspect)));
        QCOMPARE(qRound(mark.rect.width() * 100), 90);
        auto sample = [&](const QImage &render, double x) {
            return render.pixelColor(qRound((mark.rect.left() + x * mark.rect.width()) *
                                            render.width()),
                                     qRound(mark.rect.center().y() * render.height()));
        };
        const auto pasted = backend.renderSync(1);
        QVERIFY(!pasted.isNull());
        QCOMPARE(sample(pasted, .15), QColor(Qt::red));
        QCOMPARE(sample(pasted, .50), QColor(Qt::white));
        QCOMPARE(sample(pasted, .85), QColor(Qt::blue));
        backend.undo();
        QCOMPARE(backend.marks(1).size(), 0);
        QCOMPARE(sample(backend.renderSync(1), .15), QColor(Qt::white));
        QVERIFY(backend.save());
        backend.redo();
        QCOMPARE(backend.marks(1).size(), 1);
        QCOMPARE(sample(backend.renderSync(2), .15), QColor(Qt::red));
        QVERIFY(backend.save());
        Backend reopened;
        QVERIFY(reopened.openFile(path));
        reopened.setPage(1);
        QCOMPARE(reopened.marks(1).size(), 1);
        QCOMPARE(sample(reopened.renderSync(1), .85), QColor(Qt::blue));

        auto ctx = fz_new_context(nullptr, nullptr, FZ_STORE_DEFAULT);
        QVERIFY(ctx);
        pdf_document *doc = nullptr;
        pdf_page *page = nullptr;
        int pixels = 0;
        const auto fileName = QFile::encodeName(path);
        fz_var(doc);
        fz_var(page);
        fz_var(pixels);
        fz_try(ctx) {
            doc = pdf_open_document(ctx, fileName.constData());
            page = pdf_load_page(ctx, doc, 1);
            auto stamp = pdf_first_annot(ctx, page);
            if (stamp) {
                auto object = pdf_annot_stamp_image_obj(ctx, stamp);
                pixels = pdf_dict_get_int(ctx, object,
                                          rotation ? PDF_NAME(Height) : PDF_NAME(Width));
            }
        }
        fz_always(ctx) {
            fz_drop_page(ctx, reinterpret_cast<fz_page *>(page));
            pdf_drop_document(ctx, doc);
        }
        fz_catch(ctx) { qWarning("Pasted image: %s", fz_caught_message(ctx)); }
        fz_drop_context(ctx);
        QCOMPARE(pixels, qRound(mark.rect.width() * pageSize.width() * 240. / 72.));

        QImage narrow(4200, 1, QImage::Format_RGB32);
        narrow.fill(Qt::red);
        clipboard->setImage(narrow);
        reopened.pasteClipboardImage(1, {.1, .75});
        clipboard->clear();
        QCOMPARE(reopened.marks(1).size(), 2);
        const auto narrowRect = reopened.marks(1).last().rect;
        QVERIFY(narrowRect.height() > 0);
        const auto narrowAspect = narrowRect.width() * pageSize.width() /
                                  (narrowRect.height() * pageSize.height());
        QVERIFY2(qAbs(narrowAspect - 4200.) < 2., qPrintable(QString::number(narrowAspect)));
    }
    void preservedAnnotations() {
        QTemporaryDir tmp;auto path=tmp.filePath("test.pdf");fixture(path);
        auto doc=Poppler::Document::load(path);auto page=doc->page(0);
        Poppler::TextAnnotation note(Poppler::TextAnnotation::Linked);note.setBoundary({.1,.1,.04,.04});note.setContents("Keep me");page->addAnnotation(&note);
        QByteArray bytes;QBuffer buffer(&bytes);buffer.open(QIODevice::WriteOnly);auto converter=doc->pdfConverter();converter->setOutputDevice(&buffer);converter->setPDFOptions(Poppler::PDFConverter::WithChanges);QVERIFY(converter->convert());
        QFile out(path);QVERIFY(out.open(QIODevice::WriteOnly));out.write(bytes);out.close();
        Backend b;QVERIFY(b.openFile(path));b.addInk({{.4,.4},{.6,.6}},Qt::blue,2,1);QVERIFY(b.save());
        auto check=Poppler::Document::load(path);auto ann=check->page(0)->annotations();QCOMPARE(ann.size(),size_t(2));QCOMPARE(ann[0]->contents(),QString("Keep me"));
    }
    void longDocumentRegions() {
        QTemporaryDir tmp;auto path=tmp.filePath("long.pdf");
        {QPdfWriter writer(path);writer.setResolution(72);QPainter p(&writer);for(int i=0;i<120;++i){if(i)writer.newPage();p.drawText(20,40,QString("Page %1").arg(i));}}
        Backend b;QVERIFY(b.openFile(path));QCOMPARE(b.pageCount(),120);QVERIFY(b.pageSizeAt(119).height()>0);
        b.setPage(119);b.addInk({{.1,.2},{.3,.4}},Qt::blue,2,1);QVERIFY(b.save());
        b.requestPage(119,3,QRectF(0,0,.2,.2));QTRY_VERIFY_WITH_TIMEOUT(!b.frame(119).image.isNull(),3000);
        QVERIFY(b.frame(119).image.height()<800);Backend check;QVERIFY(check.openFile(path));QCOMPARE(check.marks(119).size(),1);
    }
    void selectionUnderlineRoundTrip() {
        QTemporaryDir tmp;auto path=tmp.filePath("select.pdf");fixture(path);Backend b;QVERIFY(b.openFile(path));
        QVERIFY(!b.searchText("Ideas").isEmpty());QVERIFY(b.searchText("no-such-word-999").isEmpty());
        auto rects=b.selectText(0,{0,0},{1,1});QVERIFY(!rects.isEmpty());b.copySelection();QVERIFY(QGuiApplication::clipboard()->text().contains("Ideas en movimiento"));
        b.underlineSelection(Qt::red);QVERIFY(b.save());auto check=Poppler::Document::load(path);auto annotations=check->page(0)->annotations();QCOMPARE(annotations.size(),size_t(1));
        QCOMPARE(annotations[0]->subType(),Poppler::Annotation::AHighlight);auto mark=b.marks(0).first();b.eraseAt(mark.rect.center().x(),mark.rect.center().y(),3);QCOMPARE(b.marks(0).size(),0);b.undo();QCOMPARE(b.marks(0).size(),1);QVERIFY(b.save());
        QCOMPARE(b.pageSizeAt(0),b.pageSizeAt(1));QVERIFY(b.pageSizeAt(0).height()>0);
    }
    void inlineNotesAndTemplates() {
        QTemporaryDir tmp;auto path=tmp.filePath("features.pdf");fixture(path);Backend b;QVERIFY(b.openFile(path));
        auto state=b.beginInline(0,{.2,.3});QVERIFY(!state.isEmpty());b.updateInline("Live text",{.2,.3,.4,.08},Qt::blue,16);QCOMPARE(b.inlineState().value("text").toString(),QString("Live text"));QVERIFY(b.dirty());b.finishInline();QCOMPARE(b.marks(0).size(),1);
        auto id=b.marks(0).first().id;b.beginInline(0,{.2,.3},id);b.updateInline("Edited live",{.2,.3,.4,.08},Qt::red,18);b.finishInline();b.undo();QCOMPARE(b.marks(0).first().text,QString("Live text"));b.redo();QCOMPARE(b.marks(0).first().text,QString("Edited live"));
        b.beginInline(0,{.6,.3},{},true);b.updateInline("Sticky contents",{.6,.3,.04,.04},Qt::yellow,15);b.finishInline();QCOMPARE(b.marks(0).size(),2);QCOMPARE(b.marks(0).last().kind,int(PDF_ANNOT_TEXT));
        auto before=b.pageCount();b.addTemplate("grid");QCOMPARE(b.pageCount(),before+1);QCOMPARE(b.page(),1);QVERIFY(b.save());auto external=Poppler::Document::load(path);QCOMPARE(external->numPages(),3);auto grid=external->page(1)->renderToImage();int lines=0;for(int y=50;y<300;++y)for(int x=50;x<300;++x){auto c=grid.pixelColor(x,y);if(c.red()<245)++lines;}QVERIFY(lines>1000);
        b.undo();QCOMPARE(b.pageCount(),2);b.redo();QCOMPARE(b.pageCount(),3);QVERIFY(b.save());Backend c;QVERIFY(c.openFile(path));QCOMPARE(c.pageCount(),3);QCOMPARE(c.marks(0).size(),2);QCOMPARE(c.marks(0).last().text,QString("Sticky contents"));
        b.setPage(0);b.moveAnnotation(0,id,{.3,.4,.4,.08});QVERIFY(b.annotationAt(0,{.35,.43}).value("id").toString()==id);b.rotatePage(90);QVERIFY(b.pageSize().width()>b.pageSize().height());b.undo();QVERIFY(b.pageSize().width()<b.pageSize().height());
    }
    void freeTextColorRoundTrip() {
        QTemporaryDir tmp;
        const auto source = tmp.filePath("source.pdf");
        const auto path = tmp.filePath("text-color.pdf");
        fixture(source);

        auto ctx = fz_new_context(nullptr, nullptr, FZ_STORE_DEFAULT);
        auto doc = pdf_open_document(ctx, source.toUtf8().constData());
        auto page = pdf_load_page(ctx, doc, 0);
        auto annot = pdf_create_annot(ctx, page, PDF_ANNOT_FREE_TEXT);
        pdf_set_annot_rect(ctx, annot, {110, 170, 400, 225});
        pdf_set_annot_contents(ctx, annot, "Preserve these words");
        pdf_set_annot_border_width(ctx, annot, 0);
        const float black[] = {0};
        pdf_set_annot_default_appearance(ctx, annot, "TiBo", 17, 1, black);
        pdf_update_page(ctx, page);
        pdf_save_document(ctx, doc, path.toUtf8().constData(), &pdf_default_write_options);
        pdf_drop_annot(ctx, annot);
        fz_drop_page(ctx, reinterpret_cast<fz_page *>(page));
        pdf_drop_document(ctx, doc);
        fz_drop_context(ctx);

        Backend backend;
        QVERIFY(backend.openFile(path));
        const auto original = backend.marks(0).first();
        const auto rendered = backend.renderSync(1);
        QVERIFY(!rendered.isNull());
        auto state = backend.beginInline(0, original.rect.center(), original.id);
        QCOMPARE(state.value("font").toString(), QString("TiBo"));
        QCOMPARE(backend.renderSync(1), serialRaster(source, 0, 1));
        backend.finishInline();
        QVERIFY(!backend.canUndo());
        QCOMPARE(backend.renderSync(1), rendered);

        backend.recolorFreeText(0, original.id, QColor("#2864dc"));
        QCOMPARE(backend.marks(0).first().textColor, QColor("#2864dc"));
        QCOMPARE(backend.marks(0).first().rect, original.rect);
        backend.undo();
        QCOMPARE(backend.renderSync(1), rendered);
        backend.redo();
        state = backend.beginInline(0, original.rect.center(), original.id);
        QCOMPARE(state.value("font").toString(), QString("TiBo"));
        backend.recolorInline(QColor("#dc3e48"));
        backend.finishInline(false);
        QCOMPARE(backend.marks(0).first().textColor, QColor("#2864dc"));
        backend.beginInline(0, original.rect.center(), original.id);
        backend.recolorInline(QColor("#dc3e48"));
        backend.finishInline();
        QVERIFY(backend.save());

        Backend reopened;
        QVERIFY(reopened.openFile(path));
        const auto saved = reopened.marks(0).first();
        QCOMPARE(saved.textColor, QColor("#dc3e48"));
        QCOMPARE(saved.text, original.text);
        QCOMPARE(saved.rect, original.rect);
        state = reopened.beginInline(0, saved.rect.center(), saved.id);
        QCOMPARE(state.value("font").toString(), QString("TiBo"));
        QCOMPARE(state.value("size").toDouble(), 17.);
        reopened.finishInline();
    }
    void searchableHighlightModesAndEraserGesture() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("highlight-modes.pdf");
        fixture(path);
        Backend backend;
        QVERIFY(backend.openFile(path));
        const auto hits = backend.searchText("Ideas en movimiento");
        QCOMPARE(hits.size(), 1);
        const auto hit = hits.first().toMap();
        QCOMPARE(hit.value("text").toString(), QString("Ideas en movimiento"));
        QCOMPARE(hit.value("quads").toList().size(), 1);
        QVERIFY(backend.searchText("Ideas", 1, 1).isEmpty());

        const auto rect = hit.value("rects").toList().first().toRectF();
        backend.selectText(0, {rect.left() - .002, rect.center().y()},
                           {rect.right() + .002, rect.center().y()});
        backend.highlightSelection(Qt::yellow);
        backend.highlightSelection(Qt::cyan, "b");
        backend.addInk({{.20,.30},{.42,.30}}, Qt::yellow, 12, .28, true);
        backend.addInk({{.20,.45},{.42,.45}}, Qt::blue, 2, 1);
        QVERIFY(backend.save());

        const QRectF crop(.15, .24, .4, .35);
        const double scale = 3;
        backend.requestPage(0, scale, crop);
        QTRY_COMPARE(backend.frame(0).region, crop);
        const auto croppedImage = backend.frame(0).image;
        QVERIFY(qAbs(croppedImage.width() - crop.width() * backend.pageSize().width() * scale) < 2);
        QVERIFY(qAbs(croppedImage.height() - crop.height() * backend.pageSize().height() * scale) < 2);
        const int x = qRound((.30 - crop.x()) * backend.pageSize().width() * scale);
        const int y = qRound((.45 - crop.y()) * backend.pageSize().height() * scale);
        QVERIFY(croppedImage.pixelColor(x, y).blue() > croppedImage.pixelColor(x, y).red() + 100);

        Backend reopened;
        QVERIFY(reopened.openFile(path));
        const auto highlights = reopened.highlightList();
        QCOMPARE(highlights.size(), 3);
        QMap<QString, QVariantMap> byMode;
        for (const auto &item : highlights) {
            const auto highlight = item.toMap();
            byMode[highlight.value("highlightMode").toString()] = highlight;
        }
        QCOMPARE(byMode["cursor"].value("text").toString(), QString("Ideas en movimiento"));
        QCOMPARE(byMode["sioyek"].value("text").toString(), QString("Ideas en movimiento"));
        QCOMPARE(byMode["sioyek"].value("highlightType").toString(), QString("b"));
        QVERIFY(byMode.contains("handwritten"));

        reopened.beginErase(0);
        reopened.eraseTo({.30,.25}, 3);
        reopened.eraseTo({.30,.50}, 3);
        reopened.endErase();
        QCOMPARE(reopened.marks(0).size(), 2);
        reopened.undo();
        QCOMPARE(reopened.marks(0).size(), 4);
        reopened.redo();
        QCOMPARE(reopened.marks(0).size(), 2);
        QVERIFY(reopened.save());
    }
    void pdfHighlightCommentRoundTrip() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("highlight-comment.pdf");
        fixture(path);
        Backend backend;
        QVERIFY(backend.openFile(path));
        const auto rect = backend.searchText("Ideas en movimiento").first().toMap()
                              .value("rects").toList().first().toRectF();
        const auto lastRect = backend.searchText("conectar").first().toMap()
                                  .value("rects").toList().last().toRectF();
        backend.selectText(0, {rect.left() - .002, rect.center().y()},
                           {lastRect.right() + .002, lastRect.center().y()});
        const auto source = backend.selectedText().simplified();
        QVERIFY(source.contains("conectar"));
        const QString initial = QString::fromUtf8("**Primera línea**\nSegunda línea");
        const QString edited = QString::fromUtf8("Comentario revisado · última versión");
        backend.commentSelection(Qt::yellow, QStringLiteral("  "));
        QVERIFY(backend.highlightList().isEmpty());
        backend.commentSelection(Qt::yellow, initial);
        auto highlight = [&] { return backend.highlightList().value(0).toMap(); };
        const auto id = highlight().value("id").toString();
        const auto markers = [&] { return backend.stickyNotes(0, true); };
        const auto markerRect = [&] { return markers().value(0).toMap().value("rect").toRectF(); };
        const auto markerFits = [&] {
            const auto lines = markers().first().toMap().value("lines").toList();
            return lines.size() >= 2 && markerRect().contains(lines.last().toRectF());

        };
        QVERIFY(!id.isEmpty());
        QCOMPARE(highlight().value("comment").toString(), initial);
        QCOMPARE(highlight().value("text").toString(), source);
        QCOMPARE(markers().size(), 1);
        QCOMPARE(markers().first().toMap().value("text").toString(), initial);
        QVERIFY(markerRect().intersects(rect));
        QVERIFY(markerFits());
        backend.rotatePage(90);
        QVERIFY(markerFits());
        backend.undo();
        QVERIFY(markerRect().intersects(rect));
        backend.undo();
        QVERIFY(backend.highlightList().isEmpty());
        QVERIFY(markers().isEmpty());
        backend.redo();
        backend.setHighlightComment(0, id, edited);
        QCOMPARE(highlight().value("comment").toString(), edited);
        backend.undo();
        QCOMPARE(highlight().value("comment").toString(), initial);
        backend.redo();
        QCOMPARE(highlight().value("comment").toString(), edited);
        backend.setHighlightComment(0, id, {});
        QVERIFY(highlight().value("comment").toString().isEmpty());
        QVERIFY(markers().isEmpty());
        backend.undo();
        backend.selectText(0, {rect.left() - .002, rect.center().y()},
                           {lastRect.right() + .002, lastRect.center().y()});
        backend.highlightSelection(Qt::cyan, "b");
        const auto sioyek = backend.highlightList().last().toMap();
        backend.setHighlightComment(0, sioyek.value("id").toString(), edited);
        QCOMPARE(backend.highlightList().last().toMap().value("comment").toString(), edited);
        QCOMPARE(markers().size(), 2);
        QVERIFY(backend.save());

        auto external = Poppler::Document::load(path);
        QVERIFY(external);
        const auto page = external->page(0);
        const auto annotations = page->annotations();
        QCOMPARE(annotations.size(), size_t(2));
        QCOMPARE(annotations[0]->subType(), Poppler::Annotation::AHighlight);
        QCOMPARE(annotations[0]->contents(), edited);

        Backend reopened;
        QVERIFY(reopened.openFile(path));
        const auto saved = reopened.highlightList().first().toMap();
        QCOMPARE(saved.value("text").toString(), source);
        QCOMPARE(saved.value("comment").toString(), edited);
        QCOMPARE(reopened.stickyNotes(0, true).first().toMap().value("text").toString(), edited);
    }
    void vectorFiguresAndWhiteout() {
        QTemporaryDir tmp;auto path=tmp.filePath("figures.pdf");fixture(path);Backend b;QVERIFY(b.openFile(path));
        b.addFigure("arrow",{.2,.3},{.7,.4},Qt::red,2,0,false);b.addFigure("ellipse",{.2,.5},{.5,.7},Qt::blue,2,0,false);QCOMPARE(b.marks(0).size(),2);
        auto image=b.renderSync(1);int red=0;for(int y=220;y<380;++y)for(int x=90;x<460;++x){auto c=image.pixelColor(x,y);if(c.red()>c.blue()+60)++red;}QVERIFY2(red>100,"Omasnap arrow geometry must be visible in its PDF location");
        b.addFigure("whiteout",{.05,.06},{.95,.15},Qt::black,2);auto white=b.renderSync(1);int dark=0;for(int y=55;y<115;++y)for(int x=50;x<540;++x)if(white.pixelColor(x,y).red()<180)++dark;QVERIFY2(dark==0,"The white eraser must cover existing PDF content");
        QVERIFY(b.save());auto external=Poppler::Document::load(path);QCOMPARE(external->page(0)->annotations().size(),size_t(3));b.undo();QCOMPARE(b.marks(0).size(),2);b.redo();QCOMPARE(b.marks(0).size(),3);QVERIFY(b.save());
    }
    void readerStructureAndPersistence() {
        QTemporaryDir tmp;auto original=tmp.filePath("input.pdf"),path=tmp.filePath("linked.pdf");fixture(original);
        auto ctx=fz_new_context(nullptr,nullptr,FZ_STORE_DEFAULT);auto doc=pdf_open_document(ctx,original.toUtf8().constData());auto page=pdf_load_page(ctx,doc,0);auto link=pdf_create_link(ctx,page,{40,180,180,210},"#page=2");pdf_save_document(ctx,doc,path.toUtf8().constData(),&pdf_default_write_options);fz_drop_link(ctx,link);fz_drop_page(ctx,reinterpret_cast<fz_page*>(page));pdf_drop_document(ctx,doc);fz_drop_context(ctx);
        Backend b;QVERIFY(b.openFile(path));auto links=b.pageLinks(0);QCOMPARE(links.size(),1);QCOMPARE(links[0].toMap().value("page").toInt(),1);auto rectangle=links[0].toMap().value("rect").toRectF();QCOMPARE(b.resolveReference(0,rectangle.center()).value("page").toInt(),1);
        QVariantList bookmarks{QVariantMap{{"id","chapter-one"},{"text","Chapter one"},{"page",0},{"y",0.}},QVariantMap{{"id","chapter-two"},{"text","Chapter two"},{"page",1},{"y",.2}}};b.embedBookmarks(bookmarks);auto toc=b.tableOfContents();QCOMPARE(toc.size(),2);QCOMPARE(toc[1].toMap().value("page").toInt(),1);QVERIFY(b.save());b.undo();QCOMPARE(b.tableOfContents().size(),0);b.redo();QCOMPARE(b.tableOfContents().size(),2);QVERIFY(b.save());
        auto normal=b.renderSync(1);b.setViewColors(true);auto dark=b.renderSync(1);QVERIFY(normal.pixelColor(0,0).red()>240);QVERIFY(dark.pixelColor(0,0).red()<60);QVERIFY(!b.dirty());QVERIFY(b.save());auto external=Poppler::Document::load(path);QVERIFY(external->page(0)->renderToImage().pixelColor(0,0).red()>240);
        QVariantMap data{{"marks",QVariantMap{{"a",QVariantMap{{"path",path},{"page",1}}}}}};b.setReaderData(data);Backend again;QCOMPARE(again.readerData(),data);auto exported=tmp.filePath("reader.json");QVERIFY(b.exportReader(exported));b.setReaderData({});QVERIFY(b.importReader(exported));QCOMPARE(b.readerData(),data);b.setReaderData({});
        auto files=b.listDirectory(tmp.path());QVERIFY(files.size()>=3);QVERIFY(!b.pageLines(0).isEmpty());QVERIFY(b.contentBounds(0).width()<1);QVERIFY(!b.previewPage(1,600).isNull());
    }
    void instanceReuse() {
        QTemporaryDir runtime;qputenv("TRAZO_RUNTIME_DIR",runtime.path().toUtf8());
        {InstanceBridge bridge;QSignalSpy requests(&bridge,&InstanceBridge::requestReceived);QVariantMap request{{"path","/tmp/example.pdf"},{"source","/tmp/example.tex"},{"line",42}};QVERIFY(InstanceBridge::sendToExisting(request));QTRY_COMPARE(requests.count(),1);QCOMPARE(requests.first().first().toMap(),request);}
        QVERIFY(!InstanceBridge::sendToExisting({}));qunsetenv("TRAZO_RUNTIME_DIR");
    }
    void todoBackendFeatures() {
        QTemporaryDir tmp;
        const auto path=tmp.filePath("todo.pdf");
        todoFixture(path);
        Backend backend;
        QVERIFY(backend.openFile(path));
        const auto needle=backend.searchText("needle").first().toMap();
        auto rect=needle.value("rects").toList().first().toRectF();
        QVERIFY(!backend.selectWord(0,rect.center()).isEmpty());
        QCOMPARE(backend.selectedText(),QString("needle"));
        const auto region=backend.previewBounds(1,300./842);
        QVERIFY(region.top()<110./842);
        QVERIFY(region.bottom()>300./842);
        QVERIFY(region.left()<120./595);
        const auto reference=backend.searchText("Figure 2",0,0).first().toMap();
        const auto refRect=reference.value("rects").toList().first().toRectF();
        const auto target=backend.resolveReference(0,refRect.center());
        QCOMPARE(target.value("page").toInt(),1);

        backend.setPage(0);
        backend.addInk({{.2,.3},{.3,.32}},Qt::red,2,1);
        backend.addInk({{.2,.4},{.3,.42}},Qt::red,2,1);
        backend.addInk({{.7,.4},{.8,.42}},Qt::red,2,1);
        QVariantList corners{QPointF(.1,.2),QPointF(.4,.5)};
        auto selected=backend.selectAnnotations(0,corners,true);
        QCOMPARE(selected.size(),2);
        QVariantList lasso{QPointF(.1,.2),QPointF(.4,.2),QPointF(.4,.5),QPointF(.1,.5)};
        QCOMPARE(backend.selectAnnotations(0,lasso,false).size(),2);
        QStringList ids;
        for(const auto &value:selected) ids.append(value.toMap().value("id").toString());
        backend.moveAnnotations(0,ids,{.1,.1});
        QVERIFY(qAbs(backend.marks(0).first().paths[0].first().x()-.3)<.001);
        backend.undo();
        QVERIFY(qAbs(backend.marks(0).first().paths[0].first().x()-.2)<.001);
        backend.redo();
        backend.deleteAnnotations(0,ids);
        QCOMPARE(backend.marks(0).size(),1);
        backend.undo();
        QCOMPARE(backend.marks(0).size(),3);
        const QString markdown="# Heading\n## Two\n### Three\n**bold** and <literal>";
        const auto html=backend.noteHtml(markdown);
        QVERIFY(html.contains("<h1>Heading</h1>"));
        QVERIFY(html.contains("<h2>Two</h2>"));
        QVERIFY(html.contains("<h3>Three</h3>"));
        QVERIFY(html.contains("<b>bold</b>"));
        QVERIFY(html.contains("&lt;literal&gt;"));
        backend.beginInline(0,{.6,.3},{},true);
        backend.updateInline(markdown,{.6,.3,.04,.04},Qt::yellow,15);
        backend.finishInline();
        backend.beginInline(0,{.2,.6},{},false,Qt::black,3);
        backend.updateInline("Tiny text",{.2,.6,.3,.03},Qt::black,3);
        backend.finishInline();
        QVERIFY(backend.save());
        Backend reopened;
        QVERIFY(reopened.openFile(path));
        QCOMPARE(reopened.marks(0).last().font.pointSizeF(),3.);
        QCOMPARE(reopened.marks(0)[3].text,markdown);
    }

    void annotationGroupsRetainAppearances() {
        QTemporaryDir tmp;
        Backend backend;
        backend.addTemplate("blank");
        backend.addInk({{.15,.2},{.25,.21}},Qt::red,2,1);
        for(const auto &kind:{"rectangle","circle","arrow"})
            backend.addFigure(kind,{.15,.3},{.35,.4},Qt::blue,2,0);
        backend.beginInline(0,{.15,.5},{},false,Qt::black,12);
        backend.updateInline("Grouped text",{.15,.5,.25,.04},Qt::black,12);
        backend.finishInline();
        backend.beginInline(0,{.4,.5},{},true);
        backend.updateInline("**Grouped note**",{.4,.5,.04,.04},Qt::yellow,15);
        backend.finishInline();
        const auto original=backend.marks(0);
        QCOMPARE(original.size(),6);
        const QVariantList box{QPointF(.1,.1),QPointF(.55,.6)};
        const QVariantList lasso{QPointF(.1,.1),QPointF(.55,.1),QPointF(.55,.6),QPointF(.1,.6)};
        const auto selected=backend.selectAnnotations(0,box,true);
        QCOMPARE(selected.size(),6);
        QCOMPARE(backend.selectAnnotations(0,lasso,false).size(),6);
        auto appearances=[](const QString &path) {
            QMap<int,QByteArray> streams;
            auto ctx=fz_new_context(nullptr,nullptr,FZ_STORE_DEFAULT);
            auto doc=pdf_open_document(ctx,path.toUtf8().constData());
            auto page=pdf_load_page(ctx,doc,0);
            for(auto a=pdf_first_annot(ctx,page);a;a=pdf_next_annot(ctx,a)) {
                if(pdf_annot_type(ctx,a)!=PDF_ANNOT_STAMP)continue;
                auto ap=pdf_dict_getp(ctx,pdf_annot_obj(ctx,a),"AP/N");
                auto buf=pdf_load_stream(ctx,ap);
                unsigned char *data=nullptr;auto size=fz_buffer_storage(ctx,buf,&data);
                streams[pdf_to_num(ctx,pdf_annot_obj(ctx,a))]=QByteArray(reinterpret_cast<char*>(data),size);
                fz_drop_buffer(ctx,buf);
            }
            fz_drop_page(ctx,reinterpret_cast<fz_page*>(page));
            pdf_drop_document(ctx,doc);fz_drop_context(ctx);
            return streams;
        };
        const auto path=tmp.filePath("figures.pdf");
        QVERIFY(backend.save(path));
        const auto before=appearances(path);
        QCOMPARE(before.size(),3);
        QStringList ids;
        for(const auto &item:selected)ids.append(item.toMap().value("id").toString());
        const QPointF delta(.15,.1);
        backend.moveAnnotations(0,ids,delta);
        auto moved=backend.marks(0);
        for(int i=0;i<original.size();++i)
            QVERIFY(QLineF(moved[i].rect.topLeft(),original[i].rect.topLeft()+delta).length()<.001);
        backend.undo();
        for(int i=0;i<original.size();++i)
            QVERIFY(QLineF(backend.marks(0)[i].rect.topLeft(),original[i].rect.topLeft()).length()<.001);
        backend.redo();
        QVERIFY(backend.save());
        QCOMPARE(appearances(path),before);
        Backend reopened;QVERIFY(reopened.openFile(path));
        for(const auto &mark:reopened.marks(0))if(mark.kind==PDF_ANNOT_STAMP)
            {
                auto resized=mark.rect.translated(.03,.02);
                resized.setWidth(resized.width()*1.2);resized.setHeight(resized.height()*.8);
                reopened.moveAnnotation(0,mark.id,resized);
            }
        QVERIFY(reopened.save());
        QCOMPARE(appearances(path),before);
        // An independent PDF renderer must still see the blue vector figures.
        auto external=Poppler::Document::load(path);QVERIFY(external);
        const auto image=external->page(0)->renderToImage(72,72);
        int blue=0;
        for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x){
            const auto color=image.pixelColor(x,y);
            if(color.blue()>color.red()+80)++blue;
        }
        QVERIFY(blue>100);
        backend.deleteAnnotations(0,ids);QVERIFY(backend.marks(0).isEmpty());
        backend.undo();QCOMPARE(backend.marks(0).size(),6);
    }

    void drawingToolStylesSurviveSwitchesAndRestart() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("tool-styles.pdf");
        fixture(path);
        for (int pass = 0; pass < 2; ++pass) {
            Backend backend; Theme theme(tmp.path()); Translator translator; FilePicker picker;
            QQmlApplicationEngine engine;
            engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
            engine.rootContext()->setContextProperty("backend", &backend);
            engine.rootContext()->setContextProperty("theme", &theme);
            engine.rootContext()->setContextProperty("translator", &translator);
            engine.rootContext()->setContextProperty("picker", &picker);
            engine.load(QUrl("qrc:/Main.qml"));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window);
            QVERIFY(backend.openFile(path));
            auto command = [window](const QString &text) {
                QVariant handled;
                return QMetaObject::invokeMethod(window, "executeCommand",
                                                 Q_RETURN_ARG(QVariant, handled),
                                                 Q_ARG(QVariant, text))
                       && handled.toBool();
            };
            auto color = [window] { return window->property("inkColor").value<QColor>(); };
            auto width = [window] { return window->property("penWidth").toDouble(); };

            auto penButton = visualChild(window->contentItem(), "tool_pen");
            QVERIFY(penButton);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              penButton->mapToScene(penButton->boundingRect().center()).toPoint());
            QCOMPARE(window->property("tool").toString(), QString("pen"));
            if (pass == 0) {
                QCOMPARE(color(), QColor("#000000"));
                QCOMPARE(width(), 2.0);
                auto tool = [window] { return window->property("tool").toString(); };
                QTest::keyClick(window, Qt::Key_T);
                QCOMPARE(tool(), QString("text"));
                QTest::keyClick(window, Qt::Key_P);
                QCOMPARE(tool(), QString("pen"));
                QTest::keyClick(window, Qt::Key_C);
                QCOMPARE(tool(), QString("cursor"));
                auto palette = window->findChild<QObject *>("toolOptions");
                QVERIFY(palette);
                QTest::keyClick(window, Qt::Key_C, Qt::ShiftModifier);
                QTRY_VERIFY(palette->property("opened").toBool());
                QTest::keyClick(window, Qt::Key_Escape);
                QTRY_VERIFY(!palette->property("visible").toBool());
                QTRY_VERIFY(visualChild(window->contentItem(), "reader")->hasActiveFocus());
                QTest::keyClick(window, Qt::Key_I, Qt::ShiftModifier);
                QCOMPARE(tool(), QString("circle"));
                QVERIFY(command("bind C arrow"));
                QTest::keyClick(window, Qt::Key_C);
                QCOMPARE(tool(), QString("arrow"));
                QTest::keyClick(window, Qt::Key_M);
                QTest::keyClick(window, Qt::Key_P);
                QCOMPARE(tool(), QString("arrow"));
                QTest::keyClick(window, Qt::Key_G);
                QTest::keyClick(window, Qt::Key_C, Qt::ShiftModifier);
                QVERIFY(!palette->property("visible").toBool());
                QTest::keyClick(window, Qt::Key_G);
                QTest::keyClick(window, Qt::Key_Slash);
                auto chapterSearch = window->findChild<QQuickItem *>("commandInput");
                QTRY_VERIFY(chapterSearch && chapterSearch->hasActiveFocus());
                QVERIFY(chapterSearch->property("text").toString().startsWith("chapter_search"));
                QTest::keyClick(window, Qt::Key_Escape);
                QTRY_VERIFY(visualChild(window->contentItem(), "reader")->hasActiveFocus());
                QTest::keyClick(window, Qt::Key_P);
                QCOMPARE(tool(), QString("pen"));
                QTest::keyClick(window, Qt::Key_5);
                QCOMPARE(color(), QColor("#2864dc"));
                QVERIFY(command("set_pen_width 3.5"));
                QVERIFY(command("highlighter"));
                QCOMPARE(color(), QColor("#000000"));
                QCOMPARE(width(), 2.0);
                QVERIFY(command("set_color #e7c844"));
                QVERIFY(command("set_pen_width 5.5"));
                QVERIFY(command("arrow"));
                QCOMPARE(color(), QColor("#000000"));
                QCOMPARE(width(), 2.0);
                QVERIFY(command("set_color #8b4bd2"));
                QVERIFY(command("set_pen_width 4"));
                QVERIFY(command("whiteout"));
                QCOMPARE(width(), 2.0);
                QVERIFY(command("set_pen_width 6"));
                QVERIFY(command("select_ink_lasso"));
                QVERIFY(command("set_color #ef4444"));
                QVERIFY(command("set_pen_width 7.5"));
                QVERIFY(command("set_text_size 22"));
                QVERIFY(command("pen"));
            }
            QCOMPARE(color(), QColor("#2864dc"));
            QCOMPARE(width(), 3.5);
            QVERIFY(command("highlighter"));
            QCOMPARE(color(), QColor("#e7c844"));
            QCOMPARE(width(), 5.5);
            QVERIFY(command("arrow"));
            QCOMPARE(color(), QColor("#8b4bd2"));
            QCOMPARE(width(), 4.0);
            QVERIFY(command("whiteout"));
            QCOMPARE(width(), 6.0);
            QCOMPARE(window->property("textSize").toDouble(), 22.0);
        }
    }

    void readerResumeAndCommandHistory() {
        QTemporaryDir tmp;
        const auto path=tmp.filePath("long.pdf");
        {QPdfWriter pdf(path);pdf.setResolution(72);QPainter painter(&pdf);
         for(int i=0;i<64;++i){if(i)pdf.newPage();painter.drawText(40,70,QString::number(i+1));}}
        QVariantMap saved;
        for(int pass=0;pass<2;++pass) {
            Backend backend;Theme theme(tmp.path());Translator translator;FilePicker picker;
            QQmlApplicationEngine engine;
            engine.addImageProvider("pdfpreview",new PdfPreviewProvider(&backend));
            engine.rootContext()->setContextProperty("backend",&backend);
            engine.rootContext()->setContextProperty("theme",&theme);
            engine.rootContext()->setContextProperty("translator",&translator);
            engine.rootContext()->setContextProperty("picker",&picker);
            engine.load(QUrl("qrc:/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());
            auto window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(window);
            QVERIFY(backend.openFile(path));
            auto reader=window->findChild<QObject*>("readerController");QVERIFY(reader);
            auto viewport=visualChild(window->contentItem(),"viewport");QVERIFY(viewport);
            auto input=window->findChild<QObject*>("commandInput");QVERIFY(input);
            if(!pass) {
                QTest::qWait(80);
                QTest::keyClick(window,Qt::Key_Colon);
                input->setProperty("text","goto_page 48");
                QTest::keyClick(window,Qt::Key_Return);
                QCOMPARE(backend.page(),47);
                QMetaObject::invokeMethod(window,"executeCommand",Q_ARG(QVariant,QString("set_zoom 235")));
                QTest::qWait(60);
                QMetaObject::invokeMethod(window,"scrollBy",Q_ARG(QVariant,123.),Q_ARG(QVariant,231.));
                // Close before the idle timer: the close handler must flush position.
                window->close();
                saved=backend.readingPosition(backend.path());
                QCOMPARE(saved.value("page").toInt(),47);
                QVERIFY(saved.value("y").toDouble()>0);
                QVERIFY(saved.value("x").toDouble()>0);
            } else {
                QTRY_VERIFY(!reader->property("restoring").toBool());
                QTRY_COMPARE(backend.page(),47);
                QVariant captured;
                QMetaObject::invokeMethod(window,"captureView",Q_RETURN_ARG(QVariant,captured));
                const auto view=captured.value<QJSValue>().toVariant().toMap();
                QVERIFY(qAbs(view.value("y").toDouble()-saved.value("y").toDouble())<.001);
                QVERIFY(qAbs(view.value("x").toDouble()-saved.value("x").toDouble())<.001);
                QCOMPARE(window->property("zoom").toDouble(),2.35);
                QTest::keyClick(window,Qt::Key_Colon);
                QTest::keyClick(window,Qt::Key_Up);
                QCOMPARE(input->property("text").toString(),QString("goto_page 48"));
                QTest::keyClick(window,Qt::Key_Down);
                QCOMPARE(input->property("text").toString(),QString());
                input->setProperty("text","goto_");
                QMetaObject::invokeMethod(reader,"beginRecall");
                QTest::keyClick(window,Qt::Key_Up);
                QCOMPARE(input->property("text").toString(),QString("goto_page 48"));
                QTest::keyClick(window,Qt::Key_Down);
                QCOMPARE(input->property("text").toString(),QString("goto_"));
                QTest::keyClick(window,Qt::Key_Escape);
            }
        }
        // Windows editing different PDFs must merge their independent positions.
        Backend a,b;
        auto first=a.readerData(),second=b.readerData();
        auto positions=first.value("positions").toMap();positions["one.pdf"]=QVariantMap{{"page",5}};first["positions"]=positions;a.setReaderData(first);
        positions=second.value("positions").toMap();positions["two.pdf"]=QVariantMap{{"page",9}};second["positions"]=positions;b.setReaderData(second);
        QCOMPARE(a.readingPosition("one.pdf").value("page").toInt(),5);
        QCOMPARE(a.readingPosition("two.pdf").value("page").toInt(),9);
    }

    void todoQmlPreview() {
        QTemporaryDir tmp;
        const auto path=tmp.filePath("preview.pdf");
        todoFixture(path);
        Backend backend;
        Theme theme(tmp.path());
        Translator translator;
        FilePicker picker;
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors){
            for(const auto &error:errors) warnings.append(error.toString());
        });
        engine.addImageProvider("pdfpreview",new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("theme",&theme);
        engine.rootContext()->setContextProperty("translator",&translator);
        engine.rootContext()->setContextProperty("picker",&picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY2(!engine.rootObjects().isEmpty(),qPrintable(warnings.join('\n')));
        auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(backend.openFile(path));
        backend.beginInline(1,{.4,.2},{},true);
        backend.updateInline("# Preview note\n**Saved**",{.4,.2,.04,.04},Qt::yellow,15);
        backend.finishInline();
        QVERIFY(backend.save());
        backend.setPage(0);
        QTest::qWait(150);
        auto canvas=pageCanvas(window->contentItem(),0);
        QVERIFY(canvas);
        const auto reference=backend.searchText("Figure 2",0,0).first().toMap();
        const auto rect=reference.value("rects").toList().first().toRectF();
        const auto size=canvas->property("pagePixels").toSizeF();
        const auto offset=canvas->property("viewOffset").toPointF();
        const QPoint point=canvas->mapToScene({rect.center().x()*size.width()-offset.x(),rect.center().y()*size.height()-offset.y()}).toPoint();
        const auto windowCount=QGuiApplication::topLevelWindows().size();
        QTest::mouseClick(window,Qt::RightButton,Qt::NoModifier,point);
        auto popup=window->findChild<QObject *>("referencePreview");
        QVERIFY(popup);
        QTRY_VERIFY(popup->property("visible").toBool());
        QCOMPARE(QGuiApplication::topLevelWindows().size(),windowCount);
        QCOMPARE(popup->property("x").toDouble(),(window->width()-popup->property("width").toDouble())/2);
        QCOMPARE(popup->property("y").toDouble(),(window->height()-popup->property("height").toDouble())/2);
        auto controller=window->findChild<QObject *>("readerController");
        QVERIFY(controller);
        QCOMPARE(controller->property("helperPage").toInt(),1);
        QVERIFY(controller->property("visualMark").value<QJSValue>().toVariant().toMap().isEmpty());
        const auto bounds=controller->property("helperBounds").toRectF();
        QVERIFY(bounds.top()<110./842);
        QVERIFY(bounds.bottom()>300./842);
        auto preview=visualChild(window->contentItem(),"referenceImage");
        QVERIFY(preview);
        QTRY_COMPARE(preview->property("status").toInt(),1);
        auto referencePaper=visualChild(window->contentItem(),"referencePaper_1");
        QVERIFY(referencePaper);
        const auto note=backend.stickyNotes(1).first().toMap().value("rect").toRectF();
        const auto paperWidth=referencePaper->property("paperWidth").toDouble();
        const auto paperHeight=referencePaper->property("paperHeight").toDouble();
        const auto paperLeft=referencePaper->property("paperLeft").toDouble();
        const auto notePoint=referencePaper->mapToScene({paperLeft+note.center().x()*paperWidth,note.center().y()*paperHeight}).toPoint();
        QTest::mouseMove(window,notePoint);
        QQuickItem *noteText=nullptr;
        QTRY_VERIFY((noteText=visualChild(window->contentItem(),"stickyHoverText")) && noteText->isVisible());
        QVERIFY(noteText->property("text").toString().contains("<h1>Preview note</h1>"));
        QVERIFY(!backend.dirty());
        if(!qEnvironmentVariable("TRAZO_PREVIEW").isEmpty()) {
            const auto example=qEnvironmentVariable("TRAZO_PREVIEW")+".reference.pdf";
            QFile::remove(example);
            QVERIFY(QFile::copy(path,example));
            QTest::qWait(120);
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("TRAZO_PREVIEW")+".reference.png"));
        }
        QTest::mouseMove(window,{5,5});
        QTRY_VERIFY(!noteText->isVisible());
        auto referenceViewport=visualChild(window->contentItem(),"referenceViewport");
        QVERIFY(referenceViewport);
        QCOMPARE(referenceViewport->property("scrollSpeed").toDouble(),3.);
        const double beforeX=referenceViewport->property("contentX").toDouble();
        const double beforeY=referenceViewport->property("contentY").toDouble();
        const auto center=referenceViewport->mapToScene({referenceViewport->width()/2,referenceViewport->height()/2});
        QWheelEvent pan(center,center,{-20,-30},{0,-120},Qt::NoButton,Qt::NoModifier,Qt::ScrollUpdate,false);
        QCoreApplication::sendEvent(window,&pan);
        QTRY_VERIFY_WITH_TIMEOUT(qAbs(referenceViewport->property("contentX").toDouble()-beforeX-60)<1,250);
        QVERIFY(qAbs(referenceViewport->property("contentY").toDouble()-beforeY-90)<1);
        QTest::keyClick(window,Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
    void rasterBandsAndScrollRegions_data() {
        QTest::addColumn<bool>("shaded");
        QTest::addColumn<int>("rotation");
        QTest::newRow("images-and-transparency") << false << 0;
        QTest::newRow("shading-fallback") << true << 0;
        QTest::newRow("rotated-image-fallback") << false << 13;
        QTest::newRow("quarter-turn-image") << false << 90;
        QTest::newRow("inverse-quarter-turn-image") << false << -90;
    }
    void rasterBandsAndScrollRegions() {
        QFETCH(bool, shaded);
        QFETCH(int, rotation);
        QTemporaryDir tmp;
        const auto path = tmp.filePath("bands.pdf");
        {
            QPdfWriter pdf(path);
            pdf.setResolution(72);
            pdf.setPageSize(QPageSize(QPageSize::A4));
            QPainter painter(&pdf);
            QLinearGradient gradient(0, 0, 550, 800);
            gradient.setColorAt(0, QColor("#145382"));
            gradient.setColorAt(1, QColor("#f3d489"));
            if (shaded)
                painter.fillRect(QRectF(0, 0, 550, 800), gradient);
            else
                painter.fillRect(QRectF(0, 0, 550, 800), Qt::white);
            QImage texture(180, 240, QImage::Format_ARGB32);
            for (int y = 0; y < texture.height(); ++y)
                for (int x = 0; x < texture.width(); ++x)
                    texture.setPixelColor(
                        x, y,
                        QColor(x, 255 - y, (x + y) % 256, 80 + (x + y) % 176));
            painter.save();
            painter.translate(rotation == 90 ? 500 : 60,
                              rotation == -90 ? 700 : 80);
            painter.rotate(rotation);
            painter.drawImage(QRectF(0, 0, 420, 600), texture);
            painter.restore();
            painter.setPen(QPen(QColor(120, 30, 200, 150), 7));
            painter.drawEllipse(QRectF(40, 100, 460, 600));
            painter.setPen(Qt::black);
            painter.setFont(QFont("Sans", 17));
            for (int y = 40; y < 800; y += 29)
                painter.drawText(30, y, "Band boundaries: text, images, alpha");
        }
        Backend backend;
        QVERIFY(backend.openFile(path));
        backend.addInk({{.1, .1}, {.8, .85}}, Qt::red, 7, .7);
        QVERIFY(backend.save());
        for (const double scale : {1.5, 3.}) {
            const auto expected = serialRaster(path, 0, scale);
            QVERIFY(!expected.isNull());
            const auto actual = backend.renderSync(scale);
            QCOMPARE(actual, expected);
        }
        // Scrolling must retain the same pixels in the overlap, even when
        // fractional page coordinates round to different raster origins.
        const double scale = 3.;
        const auto size = backend.pageSize();
        backend.undo();
        QImage previous = backend.renderSync(scale);
        QRect previousBounds(QPoint(0, 0), previous.size());
        for (const auto region :
             {QRectF(.13, .17, .66, .57), QRectF(.16, .21, .66, .57),
              QRectF(.11, .19, .66, .57), QRectF(.11, .19, .2, .2)}) {
            backend.requestPage(0, scale, region);
            QTRY_COMPARE(backend.frame(0).region, region);
            QTRY_COMPARE(backend.frame(0).revision, backend.revision());
            const int left = qFloor(region.left() * size.width() * scale);
            const int top = qFloor(region.top() * size.height() * scale);
            const int right = qCeil(region.right() * size.width() * scale);
            const int bottom = qCeil(region.bottom() * size.height() * scale);
            const QRect bounds(left, top, right - left, bottom - top);
            const auto image = backend.frame(0).image;
            QCOMPARE(image.size(), bounds.size());
            const QRect overlap =
                bounds.intersected(previousBounds).adjusted(2, 2, -2, -2);
            QVERIFY(!overlap.isEmpty());
            QCOMPARE(
                image.copy(overlap.translated(-bounds.topLeft())),
                previous.copy(overlap.translated(-previousBounds.topLeft())));
            previous = image;
            previousBounds = bounds;
        }
        backend.redo();
        QVERIFY(backend.save());
        Backend reopened;
        QVERIFY(reopened.openFile(path));
        QCOMPARE(reopened.renderSync(scale), serialRaster(path, 0, scale));
    }
    void queryImagePreview() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("region.pdf");
        {
            QPdfWriter pdf(path);
            pdf.setResolution(72);
            pdf.setPageSize(QPageSize(QPageSize::A4));
            pdf.setPageMargins(QMarginsF());
            QPainter painter(&pdf);
            QImage image(24, 24, QImage::Format_RGB32);
            image.fill(QColor("#e93435"));
            painter.drawImage(QRect(100, 100, 240, 240), image);
            painter.setFont(QFont("Sans", 24));
            painter.drawText(120, 420, QStringLiteral("x² + y² = z²"));
        }
        Backend backend;
        QVERIFY(backend.openFile(path));
        const auto size = backend.pageSizeAt(0);
        auto normal = [size](QPointF point) {
            return QPointF(point.x() / size.width(), point.y() / size.height());
        };

        const auto decode = [](const QVariantMap &capture) {
            const auto uri = capture.value("image").toString();
            return QImage::fromData(QByteArray::fromBase64(uri.section(',', 1).toLatin1()));
        };
        const auto rect = QRectF(normal({100, 100}), normal({340, 340}));
        const auto capture = backend.captureQueryImage(0, rect);
        QCOMPARE(capture.value("kind").toString(), QString("region"));
        QCOMPARE(capture.value("bounds").toRectF(), rect);
        QCOMPARE(capture.value("documentPath").toString(), path);
        QCOMPARE(capture.value("documentName").toString(), QString("region.pdf"));
        const auto cutout = decode(capture);
        QVERIFY(!cutout.isNull());
        QCOMPARE(cutout.width(), cutout.height());
        QVERIFY(cutout.width() <= 1200);
        const auto center = cutout.pixelColor(cutout.width() / 2,
                                              cutout.height() / 2);
        QCOMPARE(center.alpha(), 255);
        QVERIFY(qAbs(center.red() - 233) <= 2);
        QVERIFY(qAbs(center.green() - 52) <= 2);
        QVERIFY(qAbs(center.blue() - 53) <= 2);
        QVERIFY(qAbs(cutout.pixelColor(cutout.width() * 3 / 4,
                                      cutout.height() * 3 / 4).red() - 233) <= 2);

        const auto formula = decode(backend.captureQueryImage(
            0, QRectF(normal({112, 388}), normal({350, 427}))));
        QVERIFY(!formula.isNull());
        bool containsTextInk = false;
        for (int y = 1; y < formula.height() - 1; ++y) {
            for (int x = 1; x < formula.width() - 1; ++x) {
                const auto pixel = formula.pixelColor(x, y);
                containsTextInk |= pixel.alpha() == 255 && pixel.lightness() < 40;
            }
        }
        QVERIFY(containsTextInk);

        const auto narrow = decode(backend.captureQueryImage(
            0, QRectF(.1, -.01, .03, 1.03)));
        QVERIFY(!narrow.isNull());
        QVERIFY(narrow.height() > narrow.width() * 30);
        QVERIFY(narrow.height() <= 1200);
        QVERIFY(backend.captureQueryImage(0, QRectF(.1, .1, .2, 0)).isEmpty());
        QVERIFY(backend.captureQueryImage(-1).isEmpty());
        const auto fullPage = backend.captureQueryImage(0);
        QCOMPARE(fullPage.value("kind").toString(), QString("page"));
        QCOMPARE(fullPage.value("bounds").toRectF(), QRectF(0, 0, 1, 1));
        const auto page = decode(fullPage);
        QVERIFY(!page.isNull());
        QVERIFY(page.height() <= 1200);
        QVERIFY(qAbs(qreal(page.width()) / page.height()
                     - size.width() / size.height()) < .01);
        QVERIFY(backend.marks(0).isEmpty());
    }
    void queryCanvasTextSelection() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("text.pdf");
        fixture(path);
        const auto original = read(path);
        Backend backend;
        QVERIFY(backend.openFile(path));
        QQuickWindow window;
        window.resize(800, 600);
        PdfCanvas canvas(window.contentItem());
        canvas.setBackend(&backend);
        canvas.setSize(window.size());
        canvas.setProperty("drawBackground", false);
        QVERIFY(canvas.setProperty("tool", "query_text"));
        window.show();
        QTRY_VERIFY(window.isExposed());

        QSignalSpy captures(&canvas, &PdfCanvas::querySelected);
        const auto lines = backend.pageLines(0);
        QVERIFY(lines.size() >= 2);
        const auto first = lines[0].toMap().value("rect").toRectF();
        const auto second = lines[1].toMap().value("rect").toRectF();
        const auto movement = backend.searchText("movimiento").first().toMap()
                                  .value("rects").toList().first().toRectF();
        const auto select = [&](QSizeF pageSize, QPointF offset,
                                QPointF lastPoint, bool cancel) {
            canvas.setProperty("pagePixels", pageSize);
            canvas.setProperty("viewOffset", offset);
            const auto point = [&](QPointF normal) {
                return (QPointF(normal.x() * pageSize.width(),
                                normal.y() * pageSize.height()) - offset).toPoint();
            };
            const auto start = point({first.left() + .002, first.center().y()});
            const auto end = point(lastPoint);
            QTest::mousePress(&window, Qt::LeftButton, {}, start);
            QTest::mouseMove(&window, end);
            if (cancel)
                canvas.setProperty("tool", "pen");
            QTest::mouseRelease(&window, Qt::LeftButton, {}, end);
        };
        select({800, 1100}, {35, 45}, movement.center(), false);
        QCOMPARE(captures.size(), 1);
        auto selection = captures.takeFirst().first().toMap();
        QCOMPARE(selection.value("kind").toString(), QString("text"));
        QCOMPARE(selection.value("page").toInt(), 0);
        QCOMPARE(selection.value("text").toString().trimmed(),
                 QString("Ideas en movimiento"));
        const auto quads = selection.value("quads").toList();
        QVERIFY(!quads.isEmpty());
        const auto position = quads.first().toMap().value("topLeft").toPointF();
        QVERIFY(qAbs(position.x() - first.left()) < .01);
        QVERIFY(qAbs(position.y() - first.top()) < .01);

        select({1200, 1650}, {70, 80}, second.center(), false);
        QCOMPARE(captures.size(), 1);
        selection = captures.takeFirst().first().toMap();
        const auto text = selection.value("text").toString();
        QVERIFY(text.contains("Ideas en movimiento"));
        QVERIFY(text.contains("\nUn espacio para pensar"));
        QVERIFY(selection.value("quads").toList().size() > quads.size());

        select({1200, 1650}, {70, 80}, second.center(), true);
        QVERIFY(captures.isEmpty());
        QVERIFY(backend.selectedText().isEmpty());
        QVERIFY(backend.marks(0).isEmpty());
        QCOMPARE(read(path), original);
    }
    void trackpadFramePackets() {
        QQuickWindow window;
        window.resize(400, 400);
        QQuickItem surface(window.contentItem());
        surface.setSize(QSizeF(400, 400));
        TrackpadInput input;
        input.setSurface(&surface);
        window.show();
        QTRY_VERIFY(window.isExposed());
        QPointingDevice device("Physical replay", 77,
                               QInputDevice::DeviceType::TouchPad,
                               QPointingDevice::PointerType::Finger,
                               QInputDevice::Capability::Position, 5, 0);
        QSignalSpy scrolls(&input, &TrackpadInput::scrolled);
        QSignalSpy ends(&input, &TrackpadInput::scrollEnded);
        QSignalSpy zooms(&input, &TrackpadInput::zoomed);
        auto wheel = [&](QPoint delta, Qt::ScrollPhase phase,
                         QPointF pos = QPointF(100, 100)) {
            QWheelEvent event(pos, pos, delta, {0, -24}, Qt::NoButton,
                              Qt::NoModifier, phase, false,
                              Qt::MouseEventSynthesizedBySystem, &device);
            QCoreApplication::sendEvent(&window, &event);
        };
        wheel({}, Qt::ScrollBegin);
        for (int i = 0; i < 16; ++i)
            wheel({-1, -2}, Qt::ScrollUpdate);
        QCOMPARE(scrolls.size(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(scrolls.size(), 1, 250);
        QCOMPARE(scrolls.first().first().toPointF(), QPointF(16, 32));
        for (int i = 0; i < 4; ++i) {
            QTest::qWait(10);
            wheel({0, -8}, Qt::ScrollUpdate);
        }
        // The physical trace contains duplicate end packets. Keep the first
        // velocity, also when the pointer is outside the captured surface.
        wheel({}, Qt::ScrollEnd, {450, 100});
        QCOMPARE(ends.size(), 1);
        QVERIFY(ends.first().first().toPointF().y() > 100);
        wheel({}, Qt::ScrollEnd);
        QCOMPARE(ends.size(), 1);
        auto native = [&](Qt::NativeGestureType type, double value,
                          QPointF delta = {}) {
            const QPointF point(100, 100);
            QNativeGestureEvent event(type, &device, 2, point, point, point,
                                      value, delta);
            QCoreApplication::sendEvent(&window, &event);
        };
        const int before = scrolls.size();
        native(Qt::BeginNativeGesture, 0);
        native(Qt::PanNativeGesture, 0, {3, 4});
        for (int i = 0; i < 10; ++i)
            native(Qt::ZoomNativeGesture, .01);
        QCOMPARE(zooms.size(), 0);
        QTRY_COMPARE_WITH_TIMEOUT(zooms.size(), 1, 250);
        QVERIFY(qAbs(zooms.first().first().toDouble() - std::exp(.03)) < 1e-12);
        QCOMPARE(scrolls.size(), before);
        native(Qt::ZoomNativeGesture, -.02);
        native(Qt::EndNativeGesture, 0);
        QCOMPARE(zooms.size(), 2);
        QVERIFY(qAbs(zooms.last().first().toDouble() - std::exp(-.006)) <
                1e-12);
    }
    void concurrentRasterEdits() {
        QTemporaryDir tmp;
        const auto path=tmp.filePath("concurrent.pdf");
        fixture(path);
        Backend backend;
        QVERIFY(backend.openFile(path));
        const QRectF region(.1,.15,.6,.6);
        backend.requestPage(0,5,region);
        QCoreApplication::processEvents();
        for(int i=0;i<10;++i) {
            backend.addInk({{.2,.3+i*.01},{.3,.3+i*.01}},Qt::blue,2,1);
            QCoreApplication::processEvents();
        }
        QTRY_COMPARE(backend.frame(0).revision,backend.revision());
        QCOMPARE(backend.frame(0).scale,5.);
        QCOMPARE(backend.frame(0).region,region);
        QVERIFY(backend.save());
        backend.undo();
        backend.requestPage(0,6,region);
        QCoreApplication::processEvents();
        backend.rotatePage(90);
        backend.undo();
        backend.requestPage(0,5,region);
        QTRY_COMPARE(backend.frame(0).revision,backend.revision());
        QVERIFY(backend.openFile(path));
        QTRY_COMPARE(backend.frame(0).revision,backend.revision());
        QCOMPARE(backend.marks(0).size(),10);
    }
    void clipboardImageShortcut() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("pasted.pdf");
        fixture(path);
        Backend backend;
        Theme theme(tmp.path());
        Translator translator;
        FilePicker picker;
        QQmlApplicationEngine engine;
        auto context = engine.rootContext();
        context->setContextProperty("backend", &backend);
        context->setContextProperty("theme", &theme);
        context->setContextProperty("translator", &translator);
        context->setContextProperty("picker", &picker);
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(backend.openFile(path));
        QVERIFY(QTest::qWaitForWindowExposed(window));
        QMetaObject::invokeMethod(window, "goPage", Q_ARG(QVariant, 1));
        QTRY_VERIFY(pageCanvas(window->contentItem(), 1));
        auto reader = visualChild(window->contentItem(), "reader");
        QVERIFY(reader);
        reader->forceActiveFocus();

        auto clipboard = QGuiApplication::clipboard();
        QImage image(180, 120, QImage::Format_RGB32);
        image.fill(Qt::red);
        clipboard->setImage(image);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QTRY_COMPARE(backend.marks(1).size(), 1);
        QCOMPARE(backend.marks(0).size(), 0);
        QCOMPARE(backend.marks(1).first().kind, PDF_ANNOT_STAMP);

        QTest::keyClick(window, Qt::Key_Colon);
        auto command = window->findChild<QQuickItem *>("commandInput");
        QVERIFY(command);
        QTRY_VERIFY(command->hasActiveFocus());
        clipboard->setText("ordinary text");
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QTRY_COMPARE(command->property("text").toString(), QString("ordinary text"));
        QTest::keyClick(window, Qt::Key_Escape);
        QVERIFY(backend.beginInline(1, {.2, .25}).contains("page"));
        auto editor = visualChild(pageCanvas(window->contentItem(), 1), "inlineTextInput");
        QVERIFY(editor);
        QTRY_VERIFY(editor->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QTRY_COMPARE(editor->property("text").toString(), QString("ordinary text"));
        clipboard->setImage(image);
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
        QCOMPARE(editor->property("text").toString(), QString("ordinary text"));
        QCOMPARE(backend.marks(1).size(), 1);
        backend.finishInline(false);
        clipboard->clear();
    }
    void pdfSelectionContextMenu() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("selection-menu.pdf");
        fixture(path);
        Translator translator(tmp.filePath("language"));
        Theme theme(tmp.path());
        Backend backend;
        const auto originalReaderData = backend.readerData();
        FilePicker picker;
        QQmlApplicationEngine engine;
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(backend.openFile(path));
        QTRY_VERIFY(pageCanvas(window->contentItem(), 0));
        auto canvas = pageCanvas(window->contentItem(), 0);
        QTRY_VERIFY(canvas->width() > 400);

        auto menu = window->findChild<QObject *>("pdfSelectionMenu");
        QVERIFY(menu);
        const auto opened = [](QObject *popup) { return popup->property("opened").toBool(); };
        const auto closed = [](QObject *popup) { return !popup->property("visible").toBool(); };
        const auto center = [](QQuickItem *item) {
            return item->mapToScene({item->width() / 2, item->height() / 2}).toPoint();
        };
        const auto point = [&](QPointF normalized) {
            const auto size = canvas->property("pagePixels").toSizeF();
            const auto offset = canvas->property("viewOffset").toPointF();
            return canvas->mapToScene({normalized.x() * size.width() - offset.x(),
                                       normalized.y() * size.height() - offset.y()}).toPoint();
        };
        const auto hit = backend.searchText("Ideas").first().toMap();
        const auto bounds = hit.value("rects").toList().first().toRectF();
        const auto start = point({bounds.left() + .006, bounds.center().y()});
        const auto end = point({bounds.right() - .006, bounds.center().y()});
        const auto selected = point(bounds.center());
        QTest::mousePress(window, Qt::LeftButton, {}, start);
        QTest::mouseMove(window, end);
        QTest::mouseRelease(window, Qt::LeftButton, {}, end);
        QTRY_COMPARE(backend.selectedText().trimmed(), QString("Ideas"));

        QSignalSpy references(canvas, &PdfCanvas::referenceRequested);
        QTest::mouseClick(window, Qt::RightButton, {}, point({.85, bounds.center().y()}));
        QCOMPARE(references.count(), 1);
        QVERIFY(!opened(menu));
        QCOMPARE(backend.selectedText().trimmed(), QString("Ideas"));
        QTest::mouseClick(window, Qt::MiddleButton, {}, selected);
        QCOMPARE(references.count(), 2);
        QVERIFY(!opened(menu));

        QTest::mouseClick(window, Qt::RightButton, {}, selected);
        QTRY_VERIFY(opened(menu));
        auto copy = visualChild(window->contentItem(), "copyPdfSelection");
        QVERIFY(copy);
        QTest::mouseClick(window, Qt::LeftButton, {}, center(copy));
        QTRY_VERIFY(closed(menu));
        QCOMPARE(QGuiApplication::clipboard()->text().trimmed(), QString("Ideas"));

        QTest::mouseClick(window, Qt::RightButton, {}, selected);
        QTRY_VERIFY(opened(menu));
        auto repeat = visualChild(window->contentItem(), "repeatSelectionHighlight");
        QVERIFY(repeat);
        QTest::mouseClick(window, Qt::LeftButton, {}, center(repeat));
        QTRY_VERIFY(closed(menu));
        QCOMPARE(backend.highlightList().size(), 1);
        QCOMPARE(backend.highlightList().first().toMap().value("highlightMode").toString(),
                 QString("cursor"));

        QTest::mouseMove(window, selected);
        QVERIFY(QMetaObject::invokeMethod(menu, "showAt", Q_ARG(QVariant, QVariant(QPointF(selected)))));
        QTRY_VERIFY(opened(menu));
        repeat = visualChild(window->contentItem(), "repeatSelectionHighlight");
        QVERIFY(repeat);
        auto colorButton = visualChild(window->contentItem(), "selectionHighlightColorButton");
        QVERIFY(colorButton);
        QCOMPARE(center(repeat).y(), center(colorButton).y());
        QVERIFY(colorButton->property("text").toString().isEmpty());
        auto flyout = visualChild(window->contentItem(), "selectionHighlightFlyout");
        QVERIFY(flyout);
        QVERIFY(!flyout->isVisible());
        QTest::mouseMove(window, center(repeat));
        QTRY_VERIFY(flyout->isVisible());
        QTRY_VERIFY(visualChild(window->contentItem(), "selectionPdfHighlight"));
        QVERIFY(!visualChild(window->contentItem(), "selectionHighlightColor_b"));
        auto sioyek = visualChild(window->contentItem(), "selectionSioyekHighlight");
        QVERIFY(sioyek);
        // Move through the other half of the row before entering the mode flyout.
        QTest::mouseMove(window, center(colorButton));
        QTest::mouseMove(window, center(sioyek));
        QTRY_VERIFY(sioyek->property("hovered").toBool());
        QTest::qWait(220);
        QCOMPARE(visualChild(window->contentItem(), "selectionSioyekHighlight"), sioyek);
        QTest::mouseClick(window, Qt::LeftButton, {}, center(sioyek));
        QTRY_VERIFY(closed(menu));

        QTest::mouseMove(window, selected);
        QVERIFY(QMetaObject::invokeMethod(menu, "showAt", Q_ARG(QVariant, QVariant(QPointF(selected)))));
        QTRY_VERIFY(opened(menu));
        QTest::mouseMove(window, center(colorButton));
        QTRY_VERIFY(flyout->isVisible());
        QVERIFY(!visualChild(window->contentItem(), "selectionSioyekHighlight"));
        auto blue = visualChild(window->contentItem(), "selectionHighlightColor_b");
        QVERIFY(blue);
        QTest::mouseMove(window, center(blue));
        QTRY_VERIFY(blue->property("hovered").toBool());
        QTest::mouseClick(window, Qt::LeftButton, {}, center(blue));
        QTRY_VERIFY(closed(menu));

        QTest::mouseMove(window, selected);
        QVERIFY(QMetaObject::invokeMethod(menu, "showAt", Q_ARG(QVariant, QVariant(QPointF(selected)))));
        QTRY_VERIFY(opened(menu));
        repeat = visualChild(window->contentItem(), "repeatSelectionHighlight");
        QVERIFY(repeat);
        QTest::mouseClick(window, Qt::LeftButton, {}, center(repeat));
        QTRY_VERIFY(closed(menu));
        int blueSioyekCount = 0;
        for (const auto &highlight : backend.highlightList()) {
            const auto item = highlight.toMap();
            if (item.value("highlightMode") == "sioyek" && item.value("highlightType") == "b")
                ++blueSioyekCount;
        }
        QCOMPARE(blueSioyekCount, 2);

        const auto corner = QPointF(window->width() - 2, window->height() - 2);
        QVERIFY(QMetaObject::invokeMethod(menu, "showAt", Q_ARG(QVariant, QVariant(corner))));
        QTRY_VERIFY(opened(menu));
        QTest::keyClick(window, Qt::Key_Down);
        QTRY_VERIFY(repeat->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_VERIFY(flyout->isVisible());
        auto pdf = visualChild(window->contentItem(), "selectionPdfHighlight");
        QVERIFY(pdf);
        QTRY_VERIFY(pdf->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Left);
        QTRY_VERIFY(!flyout->isVisible());
        QTRY_VERIFY(repeat->hasActiveFocus());
        QTest::mouseMove(window, center(colorButton));
        QTRY_VERIFY(flyout->isVisible());
        const auto flyoutBounds = flyout->mapRectToScene(flyout->boundingRect());
        QVERIFY(QRectF(0, 0, window->width(), window->height()).contains(flyoutBounds));
        QVERIFY(flyoutBounds.right() < center(repeat).x());
        auto orange = visualChild(window->contentItem(), "selectionHighlightColor_f");
        QVERIFY(orange);
        QTest::mouseMove(window, center(repeat));
        QTest::mouseMove(window, center(orange));
        QTRY_VERIFY(orange->property("hovered").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(closed(menu));

        QTest::mouseMove(window, selected);
        QVERIFY(QMetaObject::invokeMethod(menu, "showAt", Q_ARG(QVariant, QVariant(QPointF(selected)))));
        QTRY_VERIFY(opened(menu));
        auto comment = visualChild(window->contentItem(), "commentPdfSelection");
        QVERIFY(comment);
        QTest::mouseClick(window, Qt::LeftButton, {}, center(comment));
        auto dialog = window->findChild<QObject *>("highlightCommentDialog");
        QVERIFY(dialog);
        QTRY_VERIFY(opened(dialog));
        auto input = window->findChild<QObject *>("highlightCommentInput");
        QVERIFY(input);
        input->setProperty("text", "Remember this passage");
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
        QTRY_VERIFY(closed(dialog));
        bool foundComment = false;
        for (const auto &highlight : backend.highlightList()) {
            const auto item = highlight.toMap();
            if (item.value("comment") == "Remember this passage") {
                QCOMPARE(item.value("text").toString().trimmed(), QString("Ideas"));
                QCOMPARE(item.value("highlightMode").toString(), QString("cursor"));
                foundComment = true;
            }
        }
        QVERIFY(foundComment);

        Backend restarted;
        const auto settings = restarted.readerData().value("settings").toMap();
        const auto last = settings.value("selectionHighlight").toMap();
        QCOMPARE(last.value("mode").toString(), QString("sioyek"));
        QCOMPARE(last.value("color").toString(), QString("b"));
        backend.setReaderData(originalReaderData);
    }
    void highlighterExistingCommentRoundTrip() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("highlighter-existing.pdf");
        fixture(path);
        Backend backend;
        QVERIFY(backend.openFile(path));
        const auto rect = backend.searchText("Ideas").first().toMap().value("rects").toList().first().toRectF();
        PdfCanvas canvas;
        canvas.setBackend(&backend);
        canvas.setProperty("tool", "text_highlight");
        canvas.setProperty("pagePixels", QSizeF(600, 800));
        const auto size = canvas.property("pagePixels").toSizeF();
        const QPointF start((rect.left() + .002) * size.width(), rect.center().y() * size.height());
        const QPointF end((rect.right() - .002) * size.width(), rect.center().y() * size.height());
        QMouseEvent press(QEvent::MouseButtonPress, start, start, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&canvas, &press);
        QMouseEvent move(QEvent::MouseMove, end, end, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&canvas, &move);
        QMouseEvent release(QEvent::MouseButtonRelease, end, end, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&canvas, &release);
        QCOMPARE(backend.highlightList().size(), 1);
        const auto id = backend.highlightList().first().toMap().value("id").toString();
        QSignalSpy requested(&canvas, &PdfCanvas::highlightCommentRequested);
        const QPointF pos(rect.center().x() * size.width(), rect.center().y() * size.height());
        QMouseEvent click(QEvent::MouseButtonPress, pos, pos, Qt::RightButton, Qt::RightButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&canvas, &click);
        QCOMPARE(requested.size(), 1);
        QCOMPARE(requested.first().first().toMap().value("id").toString(), id);
        backend.setHighlightComment(0, id, "Comentario Highlighter");
        QCOMPARE(backend.highlightList().size(), 1);
        QCOMPARE(backend.stickyNotes(0, true).size(), 1);
        QCOMPARE(backend.highlightList().first().toMap().value("text").toString(), QString("Ideas"));
        backend.undo();
        QCOMPARE(backend.highlightList().size(), 1);
        QVERIFY(backend.highlightList().first().toMap().value("comment").toString().isEmpty());
        backend.redo();
        QVERIFY(backend.save());
        Backend reopened;
        QVERIFY(reopened.openFile(path));
        QCOMPARE(reopened.highlightList().size(), 1);
        const auto item = reopened.highlightList().first().toMap();
        QCOMPARE(item.value("id").toString(), id);
        QCOMPARE(item.value("text").toString(), QString("Ideas"));
        QCOMPARE(item.value("comment").toString(), QString("Comentario Highlighter"));
        QCOMPARE(reopened.stickyNotes(0, true).size(), 1);
    }
    void pdfHighlightCommentDoubleClick() {
        QTemporaryDir tmp;
        const auto path = tmp.filePath("highlight-comment-ui.pdf");
        fixture(path);
        Backend backend;
        Theme theme(tmp.path());
        Translator translator(tmp.filePath("language"));
        FilePicker picker;
        QQmlApplicationEngine engine;
        engine.addImageProvider("pdfpreview", new PdfPreviewProvider(&backend));
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("picker", &picker);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(backend.openFile(path));
        PdfCanvas *canvas = nullptr;
        QTRY_VERIFY((canvas = pageCanvas(window->contentItem(), 0)));
        const auto rect = backend.searchText("Ideas").first().toMap().value("rects").toList().first().toRectF();
        const auto point = rect.center();
        backend.selectWord(0, point);
        backend.highlightSelection(Qt::yellow);
        const auto hit = [&] {
            const auto size = canvas->property("pagePixels").toSizeF();
            const auto offset = canvas->property("viewOffset").toPointF();
            return canvas->mapToScene(QPointF(point.x() * size.width(),
                                             point.y() * size.height()) - offset).toPoint();
        };
        auto *dialog = window->findChild<QObject *>("highlightCommentDialog");
        QVERIFY(dialog);
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, hit());
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(dialog->property("sourceText").toString(), QString("Ideas"));
        auto *input = visualChild(window->contentItem(), "highlightCommentInput");
        QVERIFY(input);
        QTRY_COMPARE(window->activeFocusItem(), input);
        QTest::keyClick(window, Qt::Key_X);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(backend.highlightList().first().toMap().value("comment").toString().isEmpty());
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, hit());
        QTRY_VERIFY(dialog->property("opened").toBool());
        QCOMPARE(input->property("text").toString(), QString());
        const QString markdown = "## Idea principal\n\n**Recordar**";
        input->setProperty("text", markdown);
        auto *save = visualChild(window->contentItem(), "saveHighlightComment");
        QVERIFY(save);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          save->mapToScene({save->width() / 2, save->height() / 2}).toPoint());
        QTRY_VERIFY(!dialog->property("opened").toBool());
        QCOMPARE(backend.highlightList().first().toMap().value("comment").toString(),
                 markdown);
        QTRY_VERIFY(!dialog->property("visible").toBool());
        const auto marker = [&] { return visualChild(canvas, "highlightCommentMarker"); };
        QTRY_VERIFY(marker());
        QVERIFY(marker()->width() == 13);
        const auto originalZoom = window->property("zoom").toReal();
        const auto originalSize = canvas->property("pagePixels").toSizeF();
        window->setProperty("zoom", originalZoom * 1.6);
        QTRY_VERIFY(canvas->property("pagePixels").toSizeF().width() > originalSize.width());
        const auto zoomedSize = canvas->property("pagePixels").toSizeF();
        const auto offset = canvas->property("viewOffset").toPointF();
        const auto topLeft = marker()->mapToItem(canvas, QPointF()) + offset;
        const auto bottomRight = topLeft + QPointF(marker()->width(), marker()->height());
        QVERIFY(marker()->width() == 13);
        QVERIFY(!rect.intersects(QRectF(QPointF(topLeft.x() / zoomedSize.width(),
                                             topLeft.y() / zoomedSize.height()),
                                     QPointF(bottomRight.x() / zoomedSize.width(),
                                             bottomRight.y() / zoomedSize.height()))));
        window->setProperty("zoom", originalZoom);
        QTRY_COMPARE(canvas->property("pagePixels").toSizeF(), originalSize);
        backend.undo();
        QTRY_VERIFY(!marker());
        backend.redo();
        QTRY_VERIFY(marker());
        QTest::mouseMove(window, hit());
        QTRY_VERIFY(visualChild(window->contentItem(), "stickyHoverText"));
        auto *hoverText = visualChild(window->contentItem(), "stickyHoverText");
        QTRY_VERIFY(hoverText->isVisible());
        QCOMPARE(hoverText->property("text").toString(), backend.noteHtml(markdown));
        QVERIFY(hoverText->property("text").toString().contains("<h2>Idea principal</h2>"));
        QVERIFY(hoverText->property("text").toString().contains("<b>Recordar</b>"));
        QTest::mouseMove(window, QPoint(10, 10));
        QTRY_VERIFY(!hoverText->isVisible());
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, hit());
        QTRY_VERIFY(dialog->property("opened").toBool());
        auto *preview = visualChild(window->contentItem(), "highlightCommentPreview");
        QVERIFY(preview && preview->isVisible());
        QCOMPARE(preview->property("text").toString(), backend.noteHtml(markdown));
        auto *edit = visualChild(window->contentItem(), "highlightCommentMode");
        QVERIFY(edit);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          edit->mapToScene({edit->width() / 2, edit->height() / 2}).toPoint());
        QTRY_COMPARE(window->activeFocusItem(), input);
        QCOMPARE(input->property("text").toString(), markdown);
    }
    void realQmlInteraction() {
        QTemporaryDir tmp;auto path=tmp.filePath("notes.pdf");fixture(path);
        QFile lang(tmp.filePath("language"));QVERIFY(lang.open(QIODevice::WriteOnly));lang.write("es\n");lang.close();
        Translator translator(lang.fileName());qApp->installTranslator(&translator);Theme theme(tmp.path());Backend backend;FilePicker picker;
        QQmlApplicationEngine engine;engine.addImageProvider("pdfpreview",new PdfPreviewProvider(&backend));QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError>& errors){for(const auto&e:errors)warnings<<e.toString();});
        engine.rootContext()->setContextProperty("backend",&backend);engine.rootContext()->setContextProperty("theme",&theme);
        engine.rootContext()->setContextProperty("translator",&translator);engine.rootContext()->setContextProperty("picker",&picker);
        engine.load(QUrl("qrc:/Main.qml"));QVERIFY2(!engine.rootObjects().isEmpty(),qPrintable(warnings.join('\n')));
        auto window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(window);QVERIFY(backend.openFile(path));
        QTest::qWait(300);auto canvas=qobject_cast<PdfCanvas*>(visualChild(window->contentItem(),"canvas"));QVERIFY(canvas);QVERIFY(canvas->width()>400);
        QTRY_VERIFY_WITH_TIMEOUT(!backend.frame().image.isNull(),3000);
        auto viewport=visualChild(window->contentItem(),"viewport");QVERIFY(viewport);
        QPointingDevice trackpad("Test trackpad",78,QInputDevice::DeviceType::TouchPad,QPointingDevice::PointerType::Finger,QInputDevice::Capability::Position,5,0);
        auto wheel=[&](QPoint pixels,QPoint angle,const QPointingDevice *device){QPointF point(120,240);QWheelEvent event(point,point,pixels,angle,Qt::NoButton,Qt::NoModifier,device==&trackpad?Qt::ScrollUpdate:Qt::NoScrollPhase,false,Qt::MouseEventNotSynthesized,device);QCoreApplication::sendEvent(window,&event);QTest::qWait(30);};
        for(const QString &tool:{QString("pen"),QString("select"),QString("hand")}){
            window->setProperty("tool",tool);double before=viewport->property("contentY").toDouble();wheel({0,-85},{0,-5},&trackpad);QVERIFY2(viewport->property("contentY").toDouble()>before+70,"Pixel trackpad must scroll with every tool");
        }
        double beforeWheel=viewport->property("contentY").toDouble();wheel({},{0,-120},QPointingDevice::primaryPointingDevice());QVERIFY(viewport->property("contentY").toDouble()>beforeWheel+150);
        wheel({0,-1500},{},&trackpad);QCOMPARE(backend.page(),1);
        QVERIFY(viewport->property("contentY").toDouble()>1000);
        QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));QTest::qWait(100);
        window->setProperty("zoom",4.0);QTest::qWait(100);canvas=pageCanvas(window->contentItem(),0);QVERIFY(canvas);
        const double expectedScale=canvas->property("pagePixels").toSizeF().width()/backend.pageSizeAt(0).width()*window->devicePixelRatio();
        QTRY_VERIFY_WITH_TIMEOUT(backend.frame(0).scale>=expectedScale-.01,3000);
        QVERIFY(expectedScale>4);QVERIFY(backend.frame(0).image.width()>=canvas->width()*window->devicePixelRatio()-3);
        // Mixed angle/pixel packets must preserve a purely lateral gesture.
        const double panX=viewport->property("contentX").toDouble();
        const double panY=viewport->property("contentY").toDouble();
        wheel({-120,0},{0,-120},&trackpad);
        QVERIFY(qAbs(viewport->property("contentX").toDouble()-panX-360)<1);
        QVERIFY(qAbs(viewport->property("contentY").toDouble()-panY)<1);
        auto zoomAnchor=[&]() {
            QVariant result;
            QMetaObject::invokeMethod(window,"captureZoomAnchor",Q_RETURN_ARG(QVariant,result),
                Q_ARG(QVariant,300.),Q_ARG(QVariant,250.));
            return result.value<QJSValue>().toVariant().toMap();
        };
        const auto anchorBefore=zoomAnchor();
        const double zoomBefore=window->property("zoom").toDouble();
        auto native=[&](Qt::NativeGestureType type,double value,QPointF point=QPointF(300,250),QPointF delta={}) {
            QNativeGestureEvent event(type,&trackpad,2,point,point,point,value,delta);
            QCoreApplication::sendEvent(window,&event);
            QTest::qWait(10);
        };
        native(Qt::BeginNativeGesture,0);
        native(Qt::ZoomNativeGesture,.2);
        QTRY_VERIFY_WITH_TIMEOUT(window->property("zoom").toDouble()>zoomBefore,250);
        QVERIFY(window->property("zoom").toDouble()<zoomBefore*1.1);
        const auto yDuringPinch=viewport->property("contentY").toDouble();
        wheel({0,-80},{0,-120},&trackpad);
        native(Qt::PanNativeGesture,0,{300,250},{30,60});
        QVERIFY(qAbs(viewport->property("contentY").toDouble()-yDuringPinch)<1);
        native(Qt::ZoomNativeGesture,.2,{330,280});
        const auto anchorAfter=zoomAnchor();
        QVERIFY(!anchorBefore.isEmpty());
        QVERIFY(qAbs(anchorBefore.value("x").toDouble()-anchorAfter.value("x").toDouble())<.001);
        QVERIFY(qAbs(anchorBefore.value("y").toDouble()-anchorAfter.value("y").toDouble())<.001);
        native(Qt::ZoomNativeGesture,-.4);
        native(Qt::EndNativeGesture,0);
        QTest::qWait(90);
        QVERIFY(qAbs(window->property("zoom").toDouble()-zoomBefore)<.001);
        QVERIFY(qAbs(viewport->property("contentX").toDouble()-panX-360)<1);
        QVERIFY(qAbs(viewport->property("contentY").toDouble()-panY)<1);
        auto phasedWheel=[&](QPoint pixels,QPoint angles,Qt::ScrollPhase phase){
            QWheelEvent event({120,240},{120,240},pixels,angles,Qt::NoButton,Qt::NoModifier,
                phase,false,Qt::MouseEventSynthesizedBySystem,&trackpad);
            QCoreApplication::sendEvent(window,&event);
        };
        phasedWheel({}, {},Qt::ScrollBegin);
        const auto tinyBefore=viewport->property("contentY").toDouble();
        for(int i=0;i<12;++i)phasedWheel({}, {0,-4},Qt::ScrollUpdate);
        QTest::qWait(60);
        QVERIFY(qAbs(viewport->property("contentY").toDouble()-tinyBefore)<1);
        for(int i=0;i<6;++i){QTest::qWait(10);phasedWheel({0,-12},{0,-144},Qt::ScrollUpdate);}
        QTest::qWait(20);
        const auto liftY=viewport->property("contentY").toDouble();
        phasedWheel({}, {},Qt::ScrollEnd);
        // Wayland can deliver the zero-delta end packet twice.
        phasedWheel({}, {},Qt::ScrollEnd);
        QTRY_VERIFY(viewport->property("contentY").toDouble()>liftY+15);
        phasedWheel({}, {},Qt::ScrollBegin);
        const auto stopped=viewport->property("contentY").toDouble();
        QTest::qWait(90);
        QVERIFY(qAbs(viewport->property("contentY").toDouble()-stopped)<1);
        window->setProperty("zoom",1.0);QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));QTest::qWait(100);canvas=pageCanvas(window->contentItem(),0);QVERIFY(canvas);
        QMetaObject::invokeMethod(window,"chooseTool",Q_ARG(QVariant,QString("hand")));
        QTest::keyClick(window,Qt::Key_J);QVERIFY(viewport->property("contentY").toDouble()>0);
        QTest::keyClick(window,Qt::Key_G);QTest::keyClick(window,Qt::Key_G);QCOMPARE(backend.page(),0);QVERIFY(viewport->property("contentY").toDouble()<1);
        QTest::keyClick(window,Qt::Key_G,Qt::ShiftModifier);QCOMPARE(backend.page(),1);
        QTest::keyClick(window,Qt::Key_G);QTest::keyClick(window,Qt::Key_G);QCOMPARE(backend.page(),0);
        // Open the command menu with the actual colon key and execute a page jump.
        QTest::keyClick(window,Qt::Key_Colon);
        auto commandPopup=window->findChild<QObject*>("commands");QVERIFY(commandPopup);QTRY_VERIFY(commandPopup->property("visible").toBool());
        if(!qEnvironmentVariable("TRAZO_PREVIEW").isEmpty()){QTest::qWait(200);QVERIFY(window->grabWindow().save(qEnvironmentVariable("TRAZO_PREVIEW")+".commands.png"));}
        auto commandInput=window->findChild<QObject*>("commandInput");QVERIFY(commandInput);commandInput->setProperty("text","goto_page 2");
        QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(!commandPopup->property("visible").toBool());QCOMPARE(backend.page(),1);
        QTest::keyClick(window,Qt::Key_Colon);QTRY_VERIFY(commandPopup->property("visible").toBool());commandInput->setProperty("text","fit_to_page_width");QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(!commandPopup->property("visible").toBool());
        QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));QTest::qWait(100);canvas=pageCanvas(window->contentItem(),0);window->setProperty("tool","pen");

        auto pos=[&](double x,double y){auto size=canvas->property("pagePixels").toSizeF();auto offset=canvas->property("viewOffset").toPointF();return canvas->mapToScene({size.width()*x-offset.x(),size.height()*y-offset.y()}).toPoint();};
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,pos(.12,.27));
        for(int i=0;i<45;++i)QTest::mouseMove(window,pos(.12+i*.009,.27+.023*std::sin(i*.5)),1);
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,pos(.53,.27));QCOMPARE(backend.marks(0).size(),1);
        backend.addText(.14,.34,"Una idea que merece quedarse.",QColor("#2864dc"),17);
        QTRY_VERIFY_WITH_TIMEOUT(backend.frame().revision==backend.revision(),3000);
        QVERIFY(backend.save());
        const auto output=qEnvironmentVariable("TRAZO_PREVIEW");
        if(!output.isEmpty()) {QTest::qWait(200);QVERIFY(window->grabWindow().save(output));QFile::remove(output+".pdf");QVERIFY(QFile::copy(path,output+".pdf"));auto options=window->findChild<QObject*>("toolOptions");QVERIFY(options);QMetaObject::invokeMethod(options,"open");QTest::qWait(200);QVERIFY(window->grabWindow().save(output+".drawing.png"));QMetaObject::invokeMethod(options,"close");QTRY_VERIFY(canvas->isEnabled());}
        // The pen must own its drag even inside a Flickable.
        QCOMPARE(backend.marks(0)[0].paths[0].size()>20,true);
        auto button=visualChild(window->contentItem(),"tool_text");QVERIFY(button);
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,button->mapToScene({button->width()/2,button->height()/2}).toPoint());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,pos(.2,.35));QTest::qWait(100);
        QTRY_VERIFY(backend.inlineState().contains("page"));auto inlineItem=visualChild(canvas,"inlineTextInput");QVERIFY(inlineItem);QTRY_COMPARE(inlineItem->property("text").toString(),QString("Una idea que merece quedarse."));
        QTRY_VERIFY(inlineItem->hasActiveFocus());QTest::keyClick(window,Qt::Key_Exclam);QTRY_VERIFY(backend.inlineState().value("text").toString().endsWith("!"));backend.finishInline();QCOMPARE(backend.marks(0).last().text,QString("Una idea que merece quedarse.!"));
        window->setProperty("tool","cursor");window->setProperty("stylusOnly",true);auto lineRect=backend.pageLines(0).first().toMap().value("rect").toRectF();
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,pos(lineRect.left()-.002,lineRect.center().y()));QTest::mouseMove(window,pos(lineRect.right()+.002,lineRect.center().y()));QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,pos(lineRect.right()+.002,lineRect.center().y()));backend.copySelection();QVERIFY(QGuiApplication::clipboard()->text().contains("Ideas en movimiento"));
        window->setProperty("inkColor",QColor("#dc3e48"));auto dot=visualChild(window->contentItem(),"colorIndicator");QVERIFY(dot);QCOMPARE(dot->property("color").value<QColor>(),QColor("#dc3e48"));
        window->setProperty("tool","pen"); window->setProperty("stylusOnly",true);
        const auto countBefore=backend.marks(0).size();
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,pos(.2,.4));
        QTest::mouseMove(window,pos(.3,.4));QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,pos(.3,.4));
        QCOMPARE(backend.marks(0).size(),countBefore);
        QPointingDevice stylus("Test pen",99,QInputDevice::DeviceType::Stylus,QPointingDevice::PointerType::Pen,QInputDevice::Capability::Position|QInputDevice::Capability::Pressure,1,2);
        auto tablet=[&](QEvent::Type type,double x,double y,Qt::MouseButton button,Qt::MouseButtons buttons){
            QPointF point=pos(x,y);QTabletEvent e(type,&stylus,point,point,.7,0,0,0,0,0,Qt::NoModifier,button,buttons);QCoreApplication::sendEvent(window,&e);
        };
        tablet(QEvent::TabletPress,.2,.4,Qt::LeftButton,Qt::LeftButton);
        tablet(QEvent::TabletMove,.25,.42,Qt::NoButton,Qt::LeftButton);
        tablet(QEvent::TabletRelease,.3,.4,Qt::LeftButton,Qt::NoButton);
        QCOMPARE(backend.marks(0).size(),countBefore+1);
        auto penMark=backend.marks(0).last(); QVERIFY(QLineF(penMark.paths[0][0],{.2,.4}).length()<.003);
        window->setProperty("zoom",1.5);QTest::qWait(100);
        tablet(QEvent::TabletPress,.1,.2,Qt::LeftButton,Qt::LeftButton);
        tablet(QEvent::TabletRelease,.2,.2,Qt::LeftButton,Qt::NoButton);
        QCOMPARE(backend.marks(0).size(),countBefore+2);
        QVERIFY(QLineF(backend.marks(0).last().paths[0][0],{.1,.2}).length()<.003);
        tablet(QEvent::TabletPress,.15,.2,Qt::RightButton,Qt::RightButton);
        tablet(QEvent::TabletRelease,.15,.2,Qt::RightButton,Qt::NoButton);
        QCOMPARE(backend.marks(0).size(),countBefore+1);
        QVERIFY(backend.save());
        QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,1));QTest::qWait(150);QCOMPARE(backend.page(),1);
        canvas=pageCanvas(window->contentItem(),1);QVERIFY(canvas);
        tablet(QEvent::TabletPress,.1,.2,Qt::LeftButton,Qt::LeftButton);
        tablet(QEvent::TabletRelease,.2,.2,Qt::LeftButton,Qt::NoButton);
        QCOMPARE(backend.marks(1).size(),1);QVERIFY(backend.save());
        window->setProperty("zoom",3.0);QTest::qWait(150);
        tablet(QEvent::TabletPress,.1,.1,Qt::LeftButton,Qt::LeftButton);
        for(int i=0;i<200;++i)tablet(QEvent::TabletMove,.1+i*.0002,.1+std::sin(i*.1)*.005,Qt::NoButton,Qt::LeftButton);
        tablet(QEvent::TabletRelease,.14,.1,Qt::LeftButton,Qt::NoButton);
        QCOMPARE(backend.marks(1).size(),2);
        auto run=[&](const QString &command){QVariant value;bool invoked=QMetaObject::invokeMethod(window,"executeCommand",Q_RETURN_ARG(QVariant,value),Q_ARG(QVariant,command));return invoked&&value.toBool();};
        // Exercise the palette's numeric shorthand and both search prefixes.
        QMetaObject::invokeMethod(window,"chooseTool",Q_ARG(QVariant,QString("cursor")));
        QTest::keyClick(window,Qt::Key_Colon);
        commandInput->setProperty("text","2");
        QTest::keyClick(window,Qt::Key_Return);
        QTRY_VERIFY(!commandPopup->property("visible").toBool());
        QCOMPARE(backend.page(),1);
        QTest::keyClick(window,Qt::Key_Slash);
        QTRY_VERIFY(commandPopup->property("visible").toBool());
        commandInput->setProperty("text","search a");
        QTest::keyClick(window,Qt::Key_Return);
        QTRY_VERIFY(window->property("matchIndex").toInt()>=0);
        auto activeSearchHit=[&]() {
            const auto value=window->property("matches");
            auto matches=(value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant():value).toList();
            return matches.value(window->property("matchIndex").toInt()).toMap();
        };
        QTRY_COMPARE(activeSearchHit().value("page").toInt(),1);
        QTRY_VERIFY(!commandPopup->property("visible").toBool());
        QVERIFY(run("2"));
        QTest::keyClick(window,Qt::Key_Question);
        QTRY_VERIFY(commandPopup->property("visible").toBool());
        QCOMPARE(commandInput->property("text").toString(),QString("search_backwards "));
        commandInput->setProperty("text","search_backwards a");
        QTest::keyClick(window,Qt::Key_Return);
        QTRY_COMPARE(window->property("searchDirection").toInt(),-1);
        QTRY_COMPARE(activeSearchHit().value("page").toInt(),0);
        QVERIFY(run("fit_to_page_width"));
        QTest::qWait(80);
        QVERIFY(run("1"));
        QTest::qWait(80);
        canvas=pageCanvas(window->contentItem(),0);
        QVERIFY(canvas);
        const auto word=backend.searchText("Ideas").first().toMap().value("rects").toList().first().toRectF();
        QTest::mouseDClick(window,Qt::LeftButton,Qt::NoModifier,pos(word.center().x(),word.center().y()));
        QTRY_COMPARE(backend.selectedText(),QString("Ideas"));
        QVERIFY(backend.inlineState().isEmpty());
        QVERIFY(run("visual_mark_under_cursor"));
        auto controller=window->findChild<QObject*>("readerController");
        QVERIFY(controller);
        QTest::keyClick(window,Qt::Key_Escape);
        QVERIFY(controller->property("visualMark").value<QJSValue>().toVariant().toMap().isEmpty());
        QVERIFY(run("visual_mark_under_cursor"));
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,pos(.8,.5));
        QVERIFY(controller->property("visualMark").value<QJSValue>().toVariant().toMap().isEmpty());

        QVERIFY(run("set_zoom 65"));
        QTest::qWait(80);
        QVERIFY(run("1"));
        QTest::qWait(80);
        backend.beginInline(0,{.55,.33},{},true);
        backend.updateInline("# Heading\n**Bold note**",{.55,.33,.04,.04},Qt::yellow,15);
        backend.finishInline();
        const auto stickyId=backend.marks(0).last().id;
        QTest::qWait(60);
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,pos(.56,.34));
        QTest::mouseMove(window,pos(.65,.39));
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,pos(.65,.39));
        QVERIFY(backend.inlineState().isEmpty());
        auto sticky=backend.marks(0).last();
        QCOMPARE(sticky.id,stickyId);
        QVERIFY(sticky.rect.x()>.60);
        QTest::mouseMove(window,pos(sticky.rect.center().x(),sticky.rect.center().y()));
        QQuickItem *hoverText=nullptr;
        QTRY_VERIFY((hoverText=visualChild(window->contentItem(),"stickyHoverText")) && hoverText->isVisible());
        QVERIFY(hoverText->property("text").toString().contains("<h1>Heading</h1>"));
        QVERIFY(backend.inlineState().isEmpty());
        if(!output.isEmpty()) {QTest::qWait(120);QVERIFY(window->grabWindow().save(output+".hover-note.png"));}
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,pos(sticky.rect.center().x(),sticky.rect.center().y()));
        QTRY_VERIFY(!backend.inlineState().isEmpty());
        auto markdownPreview=visualChild(canvas,"noteMarkdownPreview");
        QVERIFY(markdownPreview);
        QVERIFY(!markdownPreview->isVisible());
        auto noteInput=visualChild(canvas,"inlineTextInput");
        QVERIFY(noteInput);
        QTRY_VERIFY(noteInput->hasActiveFocus());
        QCOMPARE(noteInput->property("text").toString(),QString("# Heading\n**Bold note**"));
        if(!output.isEmpty()) {QTest::qWait(100);QVERIFY(window->grabWindow().save(output+".markdown.png"));}
        backend.finishInline();
        backend.beginInline(0,{.2,.65},{},false,Qt::black,15);
        QTest::qWait(60);
        auto liveText=visualChild(canvas,"inlineTextInput");QVERIFY(liveText);
        auto textEditor=visualChild(canvas,"placedTextEditor");QVERIFY(textEditor);
        const auto emptyWidth=textEditor->width();
        QVERIFY(emptyWidth<70);
        const auto textScale = textEditor->property("scale").toDouble();
        QVERIFY(textEditor->height() <= liveText->property("contentHeight").toDouble() + 4 * textScale + 1.);
        liveText->setProperty("text","Small text box");
        QTRY_VERIFY(textEditor->width()>emptyWidth+30);
        if(!output.isEmpty()){QTRY_COMPARE(backend.frame(0).revision,backend.revision());QTest::qWait(60);QVERIFY(window->grabWindow().save(output+".small-inline.png"));}
        const auto increase = visualChild(canvas, "increaseTextSize");
        QVERIFY(increase);
        liveText->setProperty("cursorPosition", 5);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          increase->mapToScene({increase->width()/2, increase->height()/2}).toPoint());
        QTRY_COMPARE(backend.inlineState().value("size").toDouble(), 16.);
        QTRY_VERIFY(liveText->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_COMPARE(liveText->property("text").toString(), QString("Small  text box"));
        QTRY_COMPARE(liveText->property("cursorPosition").toInt(), 6);
        const auto decrease = visualChild(canvas, "decreaseTextSize");
        QVERIFY(decrease);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          decrease->mapToScene({decrease->width()/2, decrease->height()/2}).toPoint());
        QTRY_COMPARE(backend.inlineState().value("size").toDouble(), 15.);
        QVERIFY(liveText->hasActiveFocus());

        const auto textColorButton = visualChild(canvas, "textColorButton");
        QVERIFY(textColorButton);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          textColorButton->mapToScene(textColorButton->boundingRect().center()).toPoint());
        QQuickItem *textSwatch = nullptr;
        QTRY_VERIFY((textSwatch = visualChild(window->contentItem(), "textSwatch_#dc3e48"))
                    && textSwatch->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          textSwatch->mapToScene(textSwatch->boundingRect().center()).toPoint());
        QTRY_COMPARE(backend.inlineState().value("color").value<QColor>(), QColor("#dc3e48"));
        QTRY_VERIFY(!textSwatch->isVisible());
        QVERIFY(liveText->hasActiveFocus());
        QCOMPARE(liveText->property("cursorPosition").toInt(), 6);
        QTest::keyClick(window, Qt::Key_T);
        QTest::keyClick(window, Qt::Key_P);
        QTest::keyClick(window, Qt::Key_C);
        QTest::keyClick(window, Qt::Key_C, Qt::ShiftModifier);
        QCOMPARE(liveText->property("text").toString(), QString("Small tpcc text box"));
        const auto toolStyles = backend.readerData().value("settings").toMap().value("toolStyles").toMap();
        QCOMPARE(toolStyles.value("text").toMap().value("color").toString(), QString("#dc3e48"));

        const auto fullWidth=textEditor->width();
        liveText->setProperty("text","Hi");
        QTRY_VERIFY(textEditor->width()<fullWidth-20);
        auto sizeInput=visualChild(canvas,"textSizeEditor");
        QVERIFY(sizeInput);
        sizeInput->forceActiveFocus();
        QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
        QTest::keyClick(window,Qt::Key_3);
        QTRY_COMPARE(backend.inlineState().value("size").toDouble(),3.);
        QVERIFY(!backend.inlineState().isEmpty());
        backend.finishInline(false);
        QTRY_VERIFY(!window->property("editing").toBool());
        QTRY_COMPARE(window->activeFocusItem(),visualChild(window->contentItem(),"reader"));

        const QRectF colorTestRect(.2, .54, .24, .06);
        backend.beginInline(0, colorTestRect.topLeft());
        backend.updateInline("Palette test", colorTestRect, Qt::black, 15);
        backend.finishInline();
        const auto label = backend.marks(0).last();
        QCOMPARE(backend.annotationAt(0, label.rect.center()).value("id").toString(), label.id);
        QCOMPARE(window->property("tool").toString(), QString("cursor"));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          pos(label.rect.center().x(), label.rect.center().y()));
        const auto options = visualChild(window->contentItem(), "drawingOptions");
        auto optionsPopup = window->findChild<QObject *>("toolOptions");
        QVERIFY(options);
        QVERIFY(optionsPopup);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          options->mapToScene({options->width()/2, options->height()/2}).toPoint());
        QQuickItem *swatch = nullptr;
        QTRY_VERIFY(optionsPopup->property("opened").toBool());
        QTRY_VERIFY((swatch = visualChild(window->contentItem(), "inkSwatch_#2864dc"))
                    && swatch->isVisible());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          swatch->mapToScene({swatch->width()/2, swatch->height()/2}).toPoint());
        QTRY_COMPARE(backend.marks(0).last().textColor, QColor("#2864dc"));
        QTest::keyClick(window, Qt::Key_Escape);
        backend.beginInline(0, label.rect.center(), label.id);
        QTRY_VERIFY(liveText->hasActiveFocus());
        QTRY_COMPARE(liveText->property("color").value<QColor>(), QColor("#2864dc"));
        QTest::keyClick(window, Qt::Key_Exclam);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          options->mapToScene({options->width()/2, options->height()/2}).toPoint());
        QTRY_VERIFY((swatch = visualChild(window->contentItem(), "inkSwatch_#dc3e48")));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          swatch->mapToScene({swatch->width()/2, swatch->height()/2}).toPoint());
        QTRY_COMPARE(liveText->property("color").value<QColor>(), QColor("#dc3e48"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(liveText->hasActiveFocus());
        QCOMPARE(liveText->property("text").toString(), QString("Palette test!"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(backend.inlineState().isEmpty());
        QCOMPARE(backend.marks(0).last().text, QString("Palette test!"));

        backend.beginInline(0, label.rect.center(), label.id);
        QTRY_VERIFY(liveText->hasActiveFocus());
        const auto menu = visualChild(window->contentItem(), "commandMenu");
        QVERIFY(menu);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          menu->mapToScene({menu->width()/2, menu->height()/2}).toPoint());
        auto colorCommand = window->findChild<QQuickItem *>("commandInput");
        QVERIFY(colorCommand);
        QTRY_VERIFY(colorCommand->hasActiveFocus());
        colorCommand->setProperty("text", "set_color #17815c");
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(liveText->hasActiveFocus());
        QTRY_COMPARE(liveText->property("color").value<QColor>(), QColor("#17815c"));
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(backend.inlineState().isEmpty());
        QCOMPARE(backend.marks(0).last().textColor, QColor("#17815c"));
        QCOMPARE(backend.marks(0).last().rect, label.rect);
        backend.deleteAnnotation(0, label.id);

        backend.beginInline(0, colorTestRect.topLeft());
        QTRY_VERIFY(liveText->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_A);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          options->mapToScene({options->width()/2, options->height()/2}).toPoint());
        QTRY_VERIFY((swatch = visualChild(window->contentItem(), "inkSwatch_#17815c")));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          swatch->mapToScene({swatch->width()/2, swatch->height()/2}).toPoint());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(liveText->hasActiveFocus());
        QCOMPARE(liveText->property("text").toString(), QString("a"));
        QTest::keyClick(window, Qt::Key_B);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(backend.inlineState().isEmpty());
        QCOMPARE(backend.marks(0).last().text, QString("ab"));
        QCOMPARE(backend.marks(0).last().textColor, QColor("#17815c"));
        backend.deleteAnnotation(0, backend.marks(0).last().id);

        backend.setPage(0);
        backend.addInk({{.2,.52},{.35,.53}},Qt::red,2,1);
        const auto firstStroke=backend.marks(0).last().id;
        backend.addInk({{.2,.59},{.35,.60}},Qt::blue,2,1);
        backend.addFigure("rectangle",{.22,.55},{.30,.57},Qt::black,2,0);
        const auto groupFigure=backend.marks(0).last().id;
        QTest::keyClick(window,Qt::Key_R,Qt::ControlModifier|Qt::AltModifier);
        QTRY_COMPARE(window->property("tool").toString(),QString("box_select"));
        QSignalSpy groupSelected(canvas,&PdfCanvas::inkSelected);
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,pos(.18,.50));
        QTest::mouseMove(window,pos(.37,.62));
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,pos(.37,.62));
        QCOMPARE(groupSelected.last().first().toInt(),3);
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,pos(.28,.56));
        QTest::mouseMove(window,pos(.36,.60));
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,pos(.36,.60));
        auto moved=backend.marks(0);
        const auto stroke=std::find_if(moved.begin(),moved.end(),[&](const Mark &m){return m.id==firstStroke;});
        QVERIFY(stroke!=moved.end());
        QVERIFY(stroke->paths.first().first().x()>.27);
        const auto movedFigure=std::find_if(moved.begin(),moved.end(),[&](const Mark &m){return m.id==groupFigure;});
        QVERIFY(movedFigure!=moved.end());
        QVERIFY(movedFigure->rect.left()>.29);
        if(!output.isEmpty()) {QTRY_COMPARE(backend.frame(0).revision,backend.revision());QTest::qWait(60);QVERIFY(window->grabWindow().save(output+".selection.png"));}
        QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
        moved=backend.marks(0);
        const auto restored=std::find_if(moved.begin(),moved.end(),[&](const Mark &m){return m.id==firstStroke;});
        QVERIFY(qAbs(restored->paths.first().first().x()-.2)<.002);
        auto eraseButton=visualChild(window->contentItem(),"tool_eraser");
        QVERIFY(eraseButton);
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,eraseButton->mapToScene({20,20}).toPoint());
        auto whiteChoice=visualChild(window->contentItem(),"whiteEraserChoice");
        QVERIFY(whiteChoice);
        QTRY_VERIFY(whiteChoice->isVisible());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,whiteChoice->mapToScene({40,20}).toPoint());
        QTRY_COMPARE(window->property("tool").toString(),QString("whiteout"));
        QMetaObject::invokeMethod(window,"chooseTool",Q_ARG(QVariant,QString("cursor")));
        QVERIFY(run("2"));
        QVERIFY(run("set_zoom 65"));
        QTRY_VERIFY(qAbs(pageCanvas(window->contentItem(),1)->mapToScene({0,0}).x() -
                         (window->width() - pageCanvas(window->contentItem(),1)->width()) / 2) < 2);
        window->resize(940, 700);
        QTRY_VERIFY(qAbs(pageCanvas(window->contentItem(),1)->mapToScene({0,0}).x() -
                         (window->width() - pageCanvas(window->contentItem(),1)->width()) / 2) < 2);
        QVERIFY(run("search Segunda"));
        QTRY_COMPARE(window->property("matchIndex").toInt(), 0);
        QTRY_COMPARE(backend.page(), 1);
        const auto searchShapes = window->property("searchShapes").value<QJSValue>().toVariant().toMap();
        QCOMPARE(searchShapes.value("1").toList().size(), 1);
        QVERIFY(run("toggle_search_highlights"));
        QVERIFY(!window->property("showSearchHighlights").toBool());
        QVERIFY(run("toggle_search_highlights"));
        if (!output.isEmpty()) {
            QTest::qWait(120);
            QVERIFY(window->grabWindow().save(output + ".search.png"));
        }
        window->resize(1180, 840);
        QMetaObject::invokeMethod(window,"chooseTool",Q_ARG(QVariant,QString("cursor")));window->setProperty("zoom",1.);QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));QTest::qWait(80);
        QVERIFY(run("set_mark a"));QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,1));QVERIFY(run("goto_mark a"));QTRY_COMPARE(backend.page(),0);
        QVERIFY(run("add_bookmark Test bookmark"));QVERIFY(run("goto_bookmark"));auto navigation=window->findChild<QObject*>("navigation");QVERIFY(navigation);QTRY_VERIFY(navigation->property("visible").toBool());QMetaObject::invokeMethod(navigation,"close");
        QVERIFY(run("portal"));QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,1));QTest::qWait(60);QVERIFY(run("portal"));QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));QTest::qWait(60);QVERIFY(run("goto_portal"));QTRY_COMPARE(backend.page(),1);
        QVERIFY(run("toggle_window_configuration"));auto helper=window->findChild<QObject*>("referencePreview");QVERIFY(helper);QTRY_VERIFY(helper->property("visible").toBool());QVERIFY(run("toggle_window_configuration"));QTRY_VERIFY(!helper->property("visible").toBool());
        QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));QTest::qWait(60);QVERIFY(run("bind Ctrl+J next_page"));QTest::qWait(60);window->requestActivate();QTest::keyClick(window,Qt::Key_J,Qt::ControlModifier);QTRY_COMPARE(backend.page(),1);
        QVERIFY(run("toggle_dark_mode"));QTRY_VERIFY_WITH_TIMEOUT(!backend.frame(1).image.isNull(),3000);QVERIFY(backend.frame(1).image.pixelColor(0,0).red()<60);QVERIFY(run("toggle_dark_mode"));
        QTRY_COMPARE(backend.page(),1);canvas=pageCanvas(window->contentItem(),1);QVERIFY(canvas);window->setProperty("tool","whiteout");auto beforeWhite=backend.marks(1).size();tablet(QEvent::TabletPress,.2,.2,Qt::LeftButton,Qt::LeftButton);tablet(QEvent::TabletRelease,.3,.2,Qt::LeftButton,Qt::NoButton);QCOMPARE(backend.marks(1).size(),beforeWhite+1);QCOMPARE(backend.marks(1).last().kind,int(PDF_ANNOT_INK));QCOMPARE(backend.marks(1).last().style.color(),QColor(Qt::white));
        if(!output.isEmpty()){
            window->setProperty("zoom",.8);QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,0));backend.addTemplate("grid");QMetaObject::invokeMethod(window,"goPage",Q_ARG(QVariant,1));QTest::qWait(120);
            backend.addFigure("arrow",{.18,.22},{.65,.30},QColor("#2864dc"),2,0);backend.beginInline(1,{.18,.38},{},false,QColor("#7544b9"),18);QTest::qWait(80);canvas=pageCanvas(window->contentItem(),1);QVERIFY(canvas);auto live=visualChild(canvas,"inlineTextInput");QVERIFY(live);live->setProperty("text",QString::fromUtf8("Apuntes dentro del PDF.\nUna idea, un dibujo y espacio para seguir."));QTest::qWait(120);QTRY_COMPARE_WITH_TIMEOUT(backend.frame(1).revision,backend.revision(),3000);QVERIFY(window->grabWindow().save(output+".inline.png"));backend.finishInline();
            backend.beginInline(1,{.65,.16},{},true);QTest::qWait(80);live=visualChild(canvas,"inlineTextInput");QVERIFY(live);live->setProperty("text",QString::fromUtf8("Revisar esta idea y conectar con el capítulo anterior."));QTest::qWait(120);QTRY_COMPARE_WITH_TIMEOUT(backend.frame(1).revision,backend.revision(),3000);QVERIFY(window->grabWindow().save(output+".sticky.png"));backend.finishInline();QVERIFY(backend.save(output+".pdf"));
        }
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
        qApp->removeTranslator(&translator);
    }
};
int main(int argc,char **argv) {
    QTemporaryDir readerState;qputenv("TRAZO_STATE_DIR",readerState.path().toUtf8());
    QGuiApplication app(argc,argv);QQuickStyle::setStyle("Material");
    qmlRegisterType<TrackpadInput>("Trazo",1,0,"TrackpadInput");
    qmlRegisterType<PdfRaster>("Trazo",1,0,"PdfRaster");
    qmlRegisterType<PdfCanvas>("Trazo",1,0,"PdfCanvas");qmlRegisterUncreatableType<Backend>("Trazo",1,0,"PdfBackend","backend");
    Tests tests;return QTest::qExec(&tests,argc,argv);
}
#include "trazo_tests.moc"
