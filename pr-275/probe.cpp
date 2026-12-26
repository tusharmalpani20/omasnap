// Standalone Qt probe for omacom/omasnap#275. Build with run.sh at 4dfc246.
// No production changes. GCC's -fno-access-control isolates replay from input.
#include "editor.hpp"
#include <QApplication>
#include <QFileInfo>
#include <QTemporaryDir>
#include <algorithm>
#include <cstdio>
#include <malloc.h>
#include <time.h>

static void check(bool ok, const char *what) {
  if (!ok) qFatal("check failed: %s", what);
}

static qint64 allocated() {
  const auto m = mallinfo2();
  return static_cast<qint64>(m.uordblks + m.hblkhd);
}

static qint64 threadNanos() {
  timespec t;
  check(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) == 0, "thread clock");
  return t.tv_sec * 1000000000LL + t.tv_nsec;
}

static Annotation box(int step, bool growing) {
  Annotation a;
  a.kind = Annotation::Kind::Rectangle;
  a.color = Qt::red;
  a.size = 2;
  a.start = growing ? QPointF(18 + step % 60 * 15, 180 + step / 60 * 10)
                    : QPointF(48 + step % 13 * 4, 196);
  a.end = a.start + (growing ? QPointF(9, 6) : QPointF(50, 50));
  return a;
}

int main(int argc, char **argv) {
  QTemporaryDir tmp;
  check(tmp.isValid(), "private test directory");
  for (auto key : {"XDG_RUNTIME_DIR", "XDG_CONFIG_HOME", "XDG_STATE_HOME",
                   "XDG_CACHE_HOME", "OMASNAP_RECENT_DIR", "HOME"})
    qputenv(key, tmp.path().toUtf8());
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication app(argc, argv);
  check(argc == 3, "usage: probe [layers|move|mask|outside|through] 100..2000");
  const QString mode(argv[1]);
  const int n = QString(argv[2]).toInt();
  const bool layers = mode == "layers";
  const bool cut = mode == "outside" || mode == "through";
  const bool mask = mode == "mask" || cut;
  check((layers || mask || mode == "move") && n >= 100 && n <= 2000, "args");

  CaptureData c;
  c.previewSize = c.monitor.pixelSize = QSize(960, 540);
  c.monitor.geometry = QRect(QPoint(), c.previewSize);
  c.monitor.name = "TEST";
  c.monitor.scale = 1;
  c.source = QImage(c.previewSize, QImage::Format_ARGB32_Premultiplied);
  for (int y = 0; y < c.source.height(); ++y)
    for (int x = 0; x < c.source.width(); ++x)
      c.source.setPixel(x, y, qRgb(x % 256, y % 256, (x ^ y) % 256));

  CaptureEditor e(c, CaptureEditor::CaptureMode::File);
  e.setSuppressSnapshots(true);
  check(e.waitForSnapshot(), "initial snapshot");
  QImage expectedMask;
  if (mask) {
    Annotation a;
    a.kind = Annotation::Kind::Redaction;
    a.start = {40, 34};
    a.end = {200, 114};
    a.redactionStyle = RedactionStyle::Pixelate;
    a.redactionSeed = 8123;
    a.color = Qt::black;
    e.commitAnnotate(a);
    const QImage masked = e.renderCurrentOutput();
    check(masked != c.source, "mask rendered");
    expectedMask = masked.copy(0, 0, 256, 120);
    if (cut) {
      const int y = mode == "through" ? 70 : 130;
      e.applyCutForTest({Qt::Horizontal, y, y + 10, y, y + 10});
      const auto direct = removeBand(masked, Qt::Horizontal, y, y + 10);
      check(e.renderCurrentOutput() == direct, "preserved tiles across cut");
      expectedMask = direct.copy(0, 0, 256, 120);
    }
  }
  if (!layers) e.commitAnnotate(box(0, false));
  for (int step = 1; step <= n; ++step) {
    if (layers) {
      e.commitAnnotate(box(step, true));
    } else {
      auto &a = e.annotations_.last();
      const auto b = box(step, false);
      a.start = b.start;
      a.end = b.end;
      e.commitPatch({int(e.annotations_.size()) - 1});
    }
  }
  check(e.annotationCountForTest() == (layers ? n : mask ? 2 : 1), "layer count");
  check(e.operationIndex() == 100 && e.operationLog().size() == 100, "undo depth");
  for (int i = 0; i < 20; ++i) e.replayLog();
  const auto mem = allocated();
  QVector<qint64> timings;
  timings.reserve(101);
  for (int i = 0; i < 101; ++i) {
    const auto start = threadNanos();
    e.replayLog();
    timings.push_back(threadNanos() - start);
  }
  std::ranges::sort(timings);
  const auto log = e.currentOperationLogForTest();
  const auto extra = log.base ? log.base->replay.size() : 0;
  const auto path = tmp.filePath("state.json");
  QString error;
  if (!saveOperationLog(path, log, error)) qFatal("%s", qPrintable(error));
  const auto bytes = QFileInfo(path).size();
  OperationLog read;
  if (!loadOperationLog(path, read, error)) qFatal("%s", qPrintable(error));
  CaptureEditor restored(c, CaptureEditor::CaptureMode::File, QuickOutputMode::None, read);
  restored.setSuppressSnapshots(true);
  const auto output = e.renderCurrentOutput();
  if (mask)
    check(output.copy(0, 0, 256, 120) == expectedMask, "masked pixels survived folding");
  check(output == restored.renderCurrentOutput(), "round-trip pixels");
  for (int i = 0; i < 101; ++i) restored.undoEdit();
  check(restored.operationIndex() == 0, "undo boundary");
  if (layers)
    check(restored.annotationCountForTest() == n - 100, "folded layers");
  else
    check(restored.annotations_.last().start == box(n - 100, false).start, "folded box");
  if (mask)
    check(restored.renderCurrentOutput().copy(0, 0, 256, 120) == output.copy(0, 0, 256, 120),
          "mask survived undo");
  for (int i = 0; i < 100; ++i) restored.redoEdit();
  check(restored.operationIndex() == 100 && restored.renderCurrentOutput() == output,
        "redo pixels");
  if (cut) {
    e.commitDelete({0});
    check(e.annotationCountForTest() == 1, "mask removed");
    for (int i = 1; i <= 100; ++i) {
      e.annotations_.last().start = box(i, false).start;
      e.annotations_.last().end = box(i, false).end;
      e.commitPatch({0});
    }
    check(e.operationBase() && e.operationBase()->replay.isEmpty(), "replay reclaimed");
  }
  printf("%s,%d,%lld,%lld,%lld,%.3f,%.3f\n", argv[1], n, (long long)extra,
         (long long)bytes, (long long)mem, timings[50] / 1000., timings[95] / 1000.);
}
