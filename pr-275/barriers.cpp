// Build in place of probe.cpp using the same flags, then run without arguments.
#include "editor.hpp"
#include <QApplication>
#include <QTemporaryDir>
#include <cstdio>

static void check(bool ok, const char *what) {
  if (!ok) qFatal("check failed: %s", what);
}

int main(int argc, char **argv) {
  QTemporaryDir tmp;
  check(tmp.isValid(), "private test directory");
  for (auto key : {"XDG_RUNTIME_DIR", "XDG_CONFIG_HOME", "XDG_STATE_HOME",
                   "XDG_CACHE_HOME", "OMASNAP_RECENT_DIR", "HOME"})
    qputenv(key, tmp.path().toUtf8());
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QApplication app(argc, argv);
  CaptureData c;
  c.previewSize = c.monitor.pixelSize = QSize(500, 300);
  c.monitor.geometry = QRect(QPoint(), c.previewSize);
  c.monitor.name = "TEST";
  c.monitor.scale = 1;
  c.source = QImage(c.previewSize, QImage::Format_ARGB32_Premultiplied);
  c.source.fill(Qt::black);
  for (int y = 72; y < 82; ++y)
    for (int x = 0; x < 500; ++x)
      c.source.setPixel(x, y, qRgb(255, 100, 80));

  for (const QString mode : {"redaction", "interleaved", "group", "cut", "crop"}) {
    CaptureEditor e(c, CaptureEditor::CaptureMode::File);
    e.setSuppressSnapshots(true);
    // Two clipped grids. The second holds the replay prefix open even if
    // the first mask loses its mosaic by moving away and back.
    for (int i = 0; i < 2; ++i) {
      Annotation a;
      a.kind = Annotation::Kind::Redaction;
      a.start = {20. + i * 180, 32};
      a.end = {140. + i * 180, 116};
      a.redactionSeed = 953 + i;
      a.color = Qt::black;
      e.commitAnnotate(a);
    }
    e.applyCutForTest({Qt::Horizontal, 72, 82, 72, 82});
    const auto clipped = e.renderCurrentOutput().copy(20, 32, 120, 74);
    for (int i = 0; i < 2; ++i) {
      Annotation a;
      a.kind = Annotation::Kind::Rectangle;
      a.start = {42. + i * 5, 170};
      a.end = {120. + i * 5, 220};
      a.color = i ? Qt::red : Qt::green;
      a.filled = true;
      e.commitAnnotate(a);
    }
    const auto move = [&](QVector<quint64> ids, int dx) {
      QVector<int> indices;
      for (auto id : ids) {
        for (int i = 0; i < e.annotations_.size(); ++i) {
          auto &a = e.annotations_[i];
          if (a.id != id) continue;
          a.start += QPointF(dx, 0);
          a.end += QPointF(dx, 0);
          indices.push_back(i);
        }
      }
      check(indices.size() == ids.size(), "target IDs");
      e.commitPatch(indices);
    };
    if (mode == "redaction") {
      move({1}, 8);
      move({1}, -8);
    } else {
      move({3}, 8);
      if (mode == "group") move({3,4}, 6);
      if (mode == "interleaved") move({4}, 6);
      if (mode == "cut") e.applyCutForTest({Qt::Horizontal, 140, 150, 140, 150});
      if (mode == "crop") e.commitCrop({5, 4, 460, 260});
      move({3}, -8);
    }
    const QImage expected = e.renderCurrentOutput();
    if (mode == "redaction")
      check(expected.copy(20, 32, 120, 74) != clipped, "reseeded mask");
    const auto steps = e.operationLog().size() - 2;
    for (int i = 0; i < 100; ++i)
      e.commitCanvasBoundary(CanvasBoundaryMode::Framed);
    check(e.operationBase() && e.operationBase()->replay.size() == steps, "barrier retained");
    check(e.renderCurrentOutput() == expected, "folded pixels");
    QString error;
    const auto path = tmp.filePath(mode + ".json");
    check(saveOperationLog(path, e.currentOperationLogForTest(), error), "save");
    OperationLog loaded;
    check(loadOperationLog(path, loaded, error), "restore");
    CaptureEditor reopened(c, CaptureEditor::CaptureMode::File, QuickOutputMode::None, loaded);
    reopened.setSuppressSnapshots(true);
    check(reopened.renderCurrentOutput() == expected, "reopened pixels");
    for (int i = 0; i < 100; ++i) reopened.undoEdit();
    check(reopened.renderCurrentOutput() == expected, "undo boundary pixels");
    for (int i = 0; i < 100; ++i) reopened.redoEdit();
    check(reopened.renderCurrentOutput() == expected, "redo pixels");
    printf("%s: PASS (%lld prefix steps retained)\n", qPrintable(mode), (long long)steps);
  }
}
