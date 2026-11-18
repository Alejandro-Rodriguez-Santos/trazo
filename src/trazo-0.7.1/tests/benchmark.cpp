#include "backend.h"
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QThread>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

static double ms(const QElapsedTimer &timer) {
  return timer.nsecsElapsed() / 1e6;
}

static void waitFrame(Backend &backend, int page, double scale, QRectF area) {
  QElapsedTimer timer;
  timer.start();
  for (;;) {
    QCoreApplication::processEvents();
    const auto &frame = backend.frame(page);
    if (frame.page == page && frame.revision == backend.revision() &&
        frame.scale == scale && frame.region == area && !frame.image.isNull())
      return;
    if (timer.elapsed() > 8000) {
      std::fprintf(stderr, "Frame timed out: %d %.1f\n", page, scale);
      std::exit(2);
    }
    QThread::usleep(500);
  }
}

int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  Backend backend;
  QElapsedTimer timer;
  timer.start();
  if (argc != 2) {
    std::fprintf(stderr, "Usage: bin/benchmark INPUT.pdf\n");
    return 2;
  }
  if (!backend.openFile(QString::fromLocal8Bit(argv[1])) ||
      backend.pageCount() < 2)
    return 1;
  std::printf("Open: %.1f ms, %d pages\n", ms(timer), backend.pageCount());
  const QRectF whole(0, 0, 1, 1);
  waitFrame(backend, 0, 1.5, whole);
  std::printf("Open through first frame: %.1f ms\n", ms(timer));
  QList<double> times;
  for (int page = 1; page < backend.pageCount(); ++page) {
    timer.restart();
    backend.setPage(page);
    backend.requestPage(page, 1.5, whole);
    waitFrame(backend, page, 1.5, whole);
    times.append(ms(timer));
  }
  std::sort(times.begin(), times.end());
  std::printf("Fit raster (%d pages): median %.1f ms, p95 %.1f ms\n",
              backend.pageCount() - 1, times[times.size() / 2],
              times[(times.size() * 95 + 99) / 100 - 1]);
  const int samplePage = qMin(12, backend.pageCount() - 1);
  backend.setPage(samplePage);
  times.clear();
  for (int i = 0; i < 12; ++i) {
    QRectF region(.15, .025 * i, .36, .33);
    timer.restart();
    backend.requestPage(samplePage, 5, region);
    waitFrame(backend, samplePage, 5, region);
    times.append(ms(timer));
  }
  std::sort(times.begin(), times.end());
  std::printf("Zoomed raster (12 regions): median %.1f ms\n", times[6]);
  for (int i = 0; i < 2; ++i) {
    timer.restart();
    const auto matches = backend.searchText("Warhammer");
    std::printf("Search %d: %.1f ms, %lld results\n", i + 1, ms(timer),
                static_cast<long long>(matches.size()));
  }
  times.clear();
  for (int i = 0; i < 8; ++i) {
    const int page = qMin(20 + i, backend.pageCount() - 1);
    const QRectF area(.1, .15 + i * .01, .5, .5);
    backend.requestPage(page, 5, area);
    QCoreApplication::processEvents();
    QThread::msleep(10);
    timer.restart();
    backend.annotationAt(0, {.3, .3});
    times.append(ms(timer));
    waitFrame(backend, page, 5, area);
  }
  std::sort(times.begin(), times.end());
  std::printf("Annotation query during raster (8 requests): median %.1f ms, "
              "worst %.1f ms\n",
              times[4], times.last());
  backend.setPage(samplePage);
  for (int i = 0; i < 120; ++i) {
    const double y = .05 + .007 * i;
    backend.addInk({{.12, y}, {.25, y}, {.4, y}}, Qt::red, 2, 1);
  }
  const QRectF region(.15, .275, .36, .33);
  waitFrame(backend, samplePage, 5, region);
  times.clear();
  for (int i = 0; i < 150; ++i) {
    timer.restart();
    backend.eraseAt(.25, .05 + .007 * i, 1.5);
    times.append(ms(timer));
  }
  std::sort(times.begin(), times.end());
  std::printf("Eraser (120 strokes + 30 misses): median %.2f ms, p95 %.2f ms\n",
              times[75], times[142]);
  timer.restart();
  waitFrame(backend, samplePage, 5, region);
  std::printf("Eraser final frame: %.1f ms, %lld annotations remain\n",
              ms(timer),
              static_cast<long long>(backend.marks(samplePage).size()));
}
