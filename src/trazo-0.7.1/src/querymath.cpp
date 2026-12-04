#include "backend.h"

#include <QBuffer>
#include <QFile>
#include <QJSEngine>
#include <QPainter>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QTextDocument>
#include <cmath>

QString Backend::renderQueryResponse(const QString &body, int maximumWidth) {
  maximumWidth = qBound(80, maximumWidth, 1200);
  const auto key = QString::number(maximumWidth) + ':' + body;
  if (const auto cached = m_queryMathCache.object(key))
    return *cached;

  // Code spans/fences are deliberately skipped. Incomplete delimiters stay text.
  static const QRegularExpression formula(QStringLiteral(
      R"((```[\s\S]*?```|`[^`\n]*`)|(?<!\\)\$\$([\s\S]+?)\$\$|(?<!\\)\\\[([\s\S]+?)\\\]|(?<!\\)\\\(([^\n]+?)\\\)|(?<![\\$])\$(?!\$)([^$\n]+?)(?<!\\)\$(?!\$))"));
  QString html;
  QStringList formulaTags;
  qsizetype position = 0;
  auto matches = formula.globalMatch(body);
  while (matches.hasNext()) {
    const auto match = matches.next();
    html += body.mid(position, match.capturedStart() - position);
    position = match.capturedEnd();
    if (!match.captured(1).isEmpty()) {
      html += match.captured();
      continue;
    }
    const bool display = !match.captured(2).isEmpty() || !match.captured(3).isEmpty();
    const auto source = match.captured(display ? (!match.captured(2).isEmpty() ? 2 : 3)
                                             : (!match.captured(4).isEmpty() ? 4 : 5));
    if (!m_queryMathEngine) {
      m_queryMathEngine = new QJSEngine(this);
      QFile script(":/mathjax/tex-svg.js");
      if (script.open(QIODevice::ReadOnly))
        m_queryMathEngine->evaluate(QString::fromUtf8(script.readAll()));
    }
    const auto render = m_queryMathEngine->globalObject().property("TrazoMath").property("render");
    auto svg = source.size() <= 10000 && render.isCallable()
        ? render.call({source, display}).toString() : QString{};
    static const QRegularExpression dimensions(QStringLiteral(
        R"re(width="([0-9.]+)ex" height="([0-9.]+)ex")re"));
    const auto size = dimensions.match(svg);
    if (!size.hasMatch() || svg.contains("data-mjx-error") || svg.size() > 2000000) {
      html += match.captured();
      continue;
    }
    const auto width = size.captured(1).toDouble() * 7;
    const auto height = size.captured(2).toDouble() * 7;
    if (width <= 0 || height <= 0 || height > 4096 || width > 100000) {
      html += match.captured();
      continue;
    }
    const auto scale = qMin(1., maximumWidth / width);
    const int imageWidth = qMax(1, int(std::ceil(width * scale)));
    const int imageHeight = qMax(1, int(std::ceil(height * scale)));
    svg.replace(size.captured(), QString("width=\"%1\" height=\"%2\"").arg(imageWidth).arg(imageHeight));
    svg.replace("currentColor", "#e8edf5");
    QSvgRenderer renderer(svg.toUtf8());
    if (!renderer.isValid()) {
      html += match.captured();
      continue;
    }
    QImage image(imageWidth * 2, imageHeight * 2, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    renderer.render(&painter);
    painter.end();
    QByteArray png;
    QBuffer buffer(&png);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    const auto tag = QString("<img src=\"data:image/png;base64,%1\" width=\"%2\" height=\"%3\" align=\"middle\" alt=\"%4\">")
        .arg(QString::fromLatin1(png.toBase64())).arg(imageWidth).arg(imageHeight)
        .arg(source.toHtmlEscaped());
    const auto token = QString("TRAZOMATHPLACEHOLDER%1END").arg(formulaTags.size());
    formulaTags.append(display ? "<br>" + tag + "<br>" : tag);
    html += token;
  }
  html += body.mid(position);
  QTextDocument document;
  document.setMarkdown(html, QTextDocument::MarkdownFeatures(QTextDocument::MarkdownDialectGitHub) | QTextDocument::MarkdownNoHTML);
  html = document.toHtml();
  // Do not load remote/local images or expose active links supplied by a model.
  html.remove(QRegularExpression("<img[^>]*>"));
  html.remove(QRegularExpression("</?a(?:\\s[^>]*)?>"));
  for (int i = 0; i < formulaTags.size(); ++i)
    html.replace(QString("TRAZOMATHPLACEHOLDER%1END").arg(i), formulaTags[i]);
  m_queryMathCache.insert(key, new QString(html), int(qMin<qsizetype>(INT_MAX, (key.size() + html.size()) * 2)));
  return html;
}
