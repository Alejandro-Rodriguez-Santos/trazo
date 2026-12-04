#pragma once
#include <QCache>
#include <QColor>
#include <QFont>
#include <QFutureWatcher>
#include <QImage>
#include <QPolygonF>
#include <QMutex>
#include <QObject>
#include <QRectF>
#include <QTimer>
#include <QThreadPool>
#include <QUrl>
#include <QVariantList>
#include <functional>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include <optional>

class QJSEngine;

struct MarkStyle {
  QColor colorValue;
  double widthValue = 1, opacityValue = 1;
  QColor color() const { return colorValue; }
  double width() const { return widthValue; }
  double opacity() const { return opacityValue; }
};
struct Mark {
  QString id, text;
  int page = 0;
  bool ink = true;
  int kind = PDF_ANNOT_INK;
  QRectF rect;
  QList<QVector<QPointF>> paths;
  MarkStyle style;
  QFont font;
  QColor textColor;
  QString author;
  int flags = 0;
};

struct Frame {
  QRectF region{0, 0, 1, 1};
  double scale = 1;
  QImage image;
  int page = -1;
  quint64 revision = 0;
  QString error;
  quint64 inlineSession = 0;
};

class Backend : public QObject {
  Q_OBJECT
  Q_PROPERTY(quint64 revision READ revision NOTIFY revisionChanged)
  Q_PROPERTY(QString path READ path NOTIFY changed)
  Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
  Q_PROPERTY(int pageCount READ pageCount NOTIFY changed)
  Q_PROPERTY(int page READ page WRITE setPage NOTIFY changed)
  Q_PROPERTY(QSizeF pageSize READ pageSize NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
  Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
  Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(QString status READ status NOTIFY changed)
  Q_PROPERTY(int geometryRevision READ geometryRevision NOTIFY structureChanged)
  Q_PROPERTY(QVariantMap inlineState READ inlineState NOTIFY inlineChanged)
  Q_PROPERTY(QString queryHistoryError READ queryHistoryError NOTIFY queryHistoryErrorChanged)
public:
  explicit Backend(QObject *parent = nullptr);
  ~Backend();
  int geometryRevision() const { return m_geometryRevision; }
  QVariantMap inlineState() const { return m_inlineState; }
  Q_INVOKABLE QString noteHtml(const QString &markdown) const;
  Q_INVOKABLE QVariantMap annotationAt(int page, QPointF point,
                                       bool commentableHighlightOnly = false);
  Q_INVOKABLE QVariantList annotationList(int kind = -1);
  Q_INVOKABLE QVariantList highlightList();
  Q_INVOKABLE QVariantList stickyNotes(int page, bool includeHighlights = false);
  Q_INVOKABLE void recolorFreeText(int page, const QString &id, const QColor &color);
  Q_INVOKABLE void moveAnnotation(int page, const QString &id, QRectF rect);
  Q_INVOKABLE QVariantList selectAnnotations(int page, const QVariantList &points,
                                     bool rectangular);
  Q_INVOKABLE void moveAnnotations(int page, const QStringList &ids, QPointF delta);
  Q_INVOKABLE void deleteAnnotations(int page, const QStringList &ids);
  Q_INVOKABLE void deleteAnnotation(int page, const QString &id);
  Q_INVOKABLE QVariantMap beginInline(int page, QPointF point,
                                      const QString &id = {},
                                      bool sticky = false,
                                      const QColor &chosenColor = {},
                                      double chosenSize = 15);
  Q_INVOKABLE void updateInline(const QString &text, QRectF rect,
                                const QColor &color, double size, bool autoFit = false);
  Q_INVOKABLE void recolorInline(const QColor &color);
  Q_INVOKABLE void finishInline(bool commit = true);
  Q_INVOKABLE void addTemplate(const QString &kind);
  Q_INVOKABLE void embedBookmarks(const QVariantList &bookmarks);
  Q_INVOKABLE void rotatePage(int degrees);
  Q_INVOKABLE void addFigure(const QString &kind, QPointF a, QPointF b,
                             const QColor &color, double width, int style = 0,
                             bool fill = false);
  Q_INVOKABLE void highlightSelection(const QColor &color,
                                      const QString &type = {});
  Q_INVOKABLE void commentSelection(const QColor &color, const QString &comment);
  Q_INVOKABLE void setHighlightComment(int page, const QString &id,
                                      const QString &comment);
  Q_INVOKABLE QVariantList tableOfContents();
  Q_INVOKABLE QVariantList pageLines(int page);
  Q_INVOKABLE QRectF contentBounds(int page);
  Q_INVOKABLE QVariantList listDirectory(const QString &path = {});
  Q_INVOKABLE void newWindow();
  Q_INVOKABLE QVariantList windowList();
  Q_INVOKABLE void activateWindow(const QString &address);
  Q_INVOKABLE bool exportReader(const QString &path);
  Q_INVOKABLE bool importReader(const QString &path);
  Q_INVOKABLE void executeInTerminal(const QString &command);
  Q_INVOKABLE void setViewColors(bool dark, const QColor &foreground = {},
                                 const QColor &background = {});
  Q_INVOKABLE QString selectedText() const { return m_selectionText; }
  QVariantList selectedTextQuads(int page) const;
  QImage previewPage(int page, int width);
  QImage previewRegion(int page, int width, QRectF region,
                       int maximumEdge = 0);
  Q_INVOKABLE QVariantMap captureQueryImage(
      int page, QRectF region = QRectF(0, 0, 1, 1));
  QImage previewExternal(const QString &path, int page, int width);
  Q_INVOKABLE QString previewToken(const QString &path) const {
    return QString::fromLatin1(path.toUtf8().toBase64(
        QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
  }

  Q_INVOKABLE QVariantList pageLinks(int page);
  Q_INVOKABLE QVariantMap resolveReference(int page, QPointF point);
  Q_INVOKABLE QRectF previewBounds(int page, double y);
  Q_INVOKABLE QVariantMap forwardSyncTex(const QString &source, int line);
  Q_INVOKABLE void openSyncTexSource(int page, QPointF point);
  Q_INVOKABLE QUrl syncTexLocation(int page, QPointF point);
  Q_INVOKABLE QVariantMap readerData() const { return m_readerData; }
  Q_INVOKABLE void setReaderData(const QVariantMap &data);
  Q_INVOKABLE QVariantMap readingPosition(const QString &path) const;
  Q_INVOKABLE QVariantMap queryHistory();
  Q_INVOKABLE QString renderQueryResponse(const QString &body, int maximumWidth = 400);
  Q_INVOKABLE bool renameQueryChat(const QString &id, const QString &title);
  Q_INVOKABLE QString newQueryChat();
  Q_INVOKABLE bool activateQueryChat(const QString &id);
  Q_INVOKABLE bool saveQueryPrompt(const QString &id, const QString &prompt);
  Q_INVOKABLE bool saveQueryDraft(const QString &id, const QString &prompt,
                                 const QVariantList &attachments);
  Q_INVOKABLE bool appendQueryTurn(const QString &id, const QString &question,
                                  const QString &response,
                                  const QVariantList &attachedSelections);
  Q_INVOKABLE bool replaceQueryResponse(const QString &id, int index, const QString &response);
  Q_INVOKABLE QVariantMap queryProfile();
  Q_INVOKABLE QVariantList queryProfiles();
  Q_INVOKABLE bool selectQueryProfile(const QString &provider, const QString &model);
  Q_INVOKABLE bool saveQueryProfile(const QString &provider, const QString &model);
  QString queryHistoryError() const { return m_queryHistoryError; }
  QString path() const { return m_path; }
  QString fileName() const;
  int pageCount() const { return m_pages; }
  int page() const { return m_page; }
  QSizeF pageSize() const { return m_size; }
  bool dirty() const { return m_textActive || m_savedIndex != m_index; }
  bool canUndo() const { return m_index > 0; }
  bool canRedo() const { return m_index < m_steps; }
  bool loaded() const { return m_pages > 0; }
  bool busy() const { return m_worker.isRunning(); }
  QString status() const { return m_status; }
  quint64 revision() const { return m_revision; }
  const Frame &frame() const { return frame(m_page); }
  const Frame &frame(int page) const;
  Q_INVOKABLE QSizeF pageSizeAt(int page) const;
  void requestPage(int page, double scale, QRectF region = QRectF(0, 0, 1, 1));
  Q_INVOKABLE QVariantList selectText(int page, QPointF a, QPointF b,
                                      bool wholeWords = false);
  Q_INVOKABLE QVariantList selectWord(int page, QPointF point);
  Q_INVOKABLE QVariantList searchText(const QString &query, int first = 0,
                                      int last = -1);
  Q_INVOKABLE void searchDocument(const QString &query, int first, int last);
  Q_INVOKABLE void cancelSearch();
  bool textSelectionContains(int page, QPointF point) const;
  Q_INVOKABLE void clearTextSelection();
  Q_INVOKABLE void copySelection();
  Q_INVOKABLE void pasteClipboardImage(int page, QPointF center);
  Q_INVOKABLE void underlineSelection(const QColor &color);
  Q_INVOKABLE bool openFile(const QString &path);
  Q_INVOKABLE bool save(const QString &target = {});
  Q_INVOKABLE void setPage(int page);
  Q_INVOKABLE void undo();
  Q_INVOKABLE void redo();
  Q_INVOKABLE void requestRender(double scale);
  Q_INVOKABLE void addText(double x, double y, const QString &text,
                           const QColor &color, double size,
                           const QString &id = {});
  Q_INVOKABLE void eraseAt(double x, double y, double radius);
  void beginErase(int page);
  void eraseTo(QPointF point, double radius);
  void endErase();
  Q_INVOKABLE void editTextAt(double x, double y);
  quint64 addInk(const QVector<QPointF> &points, const QColor &color,
                 double width, double opacity, bool highlighter = false);
  QList<Mark> marks(int page);
  QImage renderSync(double scale);
  void fail(const QString &message);
signals:
  void queryHistoryErrorChanged();
  void pageStructureChanged(int at, int delta);
  void opened(const QString &path);
  void leavingDocument();
  void structureChanged();
  void inlineChanged();
  void changed();
  void revisionChanged();
  void busyChanged();
  void rendered(int page = -1);
  void searchFinished(const QVariantList &results);
  void error(const QString &message);
  void textRequested(double x, double y, const QString &text, const QString &id,
                     const QColor &color, double size);

private:
  void setQueryHistoryError(const QString &message);
  bool editQueryHistory(const std::function<bool(QVariantMap &)> &edit);
  void addSelectionHighlight(const QColor &color, const QString &type,
                             const QString &comment);
  bool attempt(const std::function<void()> &action, QString *error = nullptr);
  void edit(const QString &label,
            const std::function<void(pdf_page *)> &action);
  struct PageState {
    pdf_obj *annots = nullptr;
    QMap<int, pdf_obj *> objects;
  };
  struct HistoryEntry {
    int page;
    PageState before, after;
    bool global = false;
    pdf_obj *insertedPage = nullptr;
    pdf_obj *pageDictionaryBefore = nullptr, *pageDictionaryAfter = nullptr;
  };
  bool m_textActive = false;
  quint64 m_inlineSession = 0;
  int m_geometryRevision = 0;
  QString m_inlineId, m_inlineOriginal;
  int m_inlinePage = 0;
  bool m_inlineSticky = false;
  bool m_inlineModified = false;
  QVariantMap m_inlineState, m_readerData;
  QString m_queryHistoryError;
  QJSEngine *m_queryMathEngine = nullptr;
  QCache<QString, QString> m_queryMathCache{8 * 1024 * 1024};
  PageState m_inlineBefore;
  void rebuildGeometry();
  void record(HistoryEntry entry);
  void readReaderData();
  QList<HistoryEntry> m_history;
  PageState capturePage(pdf_page *page);
  void freeState(PageState &state);
  void clearHistory();
  void restorePage(int page, const PageState &state);
  void historyChanged();
  void requestEditedPage(int page);
  QVariantList annotations(int kind, bool highlightsOnly);
  fz_stext_page *textPage(int number);
  void clearPageCaches();
  QVariantList searchPage(int number, const QByteArray &query);
  QImage renderPage(int page, double scale, QString *error,
                    QRectF region = QRectF(0, 0, 1, 1),
                    quint64 *inlineSession = nullptr);
  void startRender();
  bool diskUnchanged() const;
  fz_context *m_ctx = nullptr;
  QMutex m_fitzMutexes[FZ_LOCK_MAX];
  fz_locks_context m_fitzLockContext{};
  pdf_document *m_doc = nullptr;
  QMutex m_mutex;
  QFutureWatcher<Frame> m_worker;
  QThreadPool m_rasterPool;
  QTimer m_renderTimer, m_searchTimer;
  QByteArray m_searchQuery;
  QVariantList m_searchResults;
  int m_searchPage = 0, m_searchEnd = -1;
  Frame m_frame;
  QCache<int, Frame> m_frames{256 * 1024};
  struct Raster {
    fz_context *context;
    fz_pixmap *pixmap;
    double scale;
    ~Raster() { fz_drop_pixmap(context, pixmap); }
  };
  struct TextPage {
    fz_context *context;
    fz_stext_page *page;
    ~TextPage() { fz_drop_stext_page(context, page); }
  };
  struct DisplayList {
    fz_context *context;
    fz_display_list *list;
    bool supportsBands = true;
    ~DisplayList() { fz_drop_display_list(context, list); }
  };
  QCache<int, Raster> m_rasters{64 * 1024};
  QCache<int, TextPage> m_textPages{64};
  QCache<int, DisplayList> m_displayLists{4};
  quint64 m_renderGeneration = 0;
  struct Request {
    double scale;
    QRectF region;
  };
  QMap<int, Request> m_requests;
  QMap<int, Request> m_pageViews;
  int m_activePage = -1;
  Request m_activeRequest{};
  quint64 m_activeRevision = 0;
  int m_erasePage = -1, m_eraseHistory = -1;
  QList<Mark> m_eraseMarks;
  std::optional<QPointF> m_erasePoint;
  QList<QSizeF> m_sizes;
  QVector<fz_quad> m_selection;
  int m_selectionPage = -1;
  QString m_selectionText;
  QString m_path, m_status;
  QByteArray m_diskHash;
  int m_pages = 0, m_page = 0, m_index = 0, m_savedIndex = 0, m_steps = 0;
  QSizeF m_size;
  quint64 m_revision = 0, m_notifiedRevision = 0;
  double m_scale = 1.5;
  bool m_dark = false;
  QColor m_customForeground, m_customBackground;
};
