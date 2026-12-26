#include "editor.hpp"
#include <QApplication>
#include <QTemporaryDir>
#include <QTest>
#include <cstdio>
QImage expected(const QImage &image, Qt::KeyboardModifier m) {
  const bool turn = m == Qt::NoModifier || m == Qt::ShiftModifier;
  QImage output(turn ? image.size().transposed() : image.size(),
                image.format());
  int w = image.width(), h = image.height();
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      QRgb c = image.pixel(x, y);
      if (m == Qt::NoModifier)
        output.setPixel(h - y - 1, x, c);
      if (m == Qt::ShiftModifier)
        output.setPixel(y, w - x - 1, c);
      if (m == Qt::ControlModifier)
        output.setPixel(w - x - 1, y, c);
      if (m == Qt::AltModifier)
        output.setPixel(x, h - y - 1, c);
    }
  return output;
}
bool runRotationSmoke(QString &error) {
  QTemporaryDir dir;
  const std::array modes{Qt::NoModifier, Qt::ShiftModifier, Qt::ControlModifier,
                         Qt::AltModifier};
  QImage source(39, 36, QImage::Format_ARGB32_Premultiplied);
  for (int y = 0; y < 36; ++y)
    for (int x = 0; x < 39; ++x)
      source.setPixelColor(
          x, y, QColor(x * 5, y * 5, 2 * x + y, (x + y) % 3 == 0 ? 88 : 255));
  OperationLog initial;
  initial.previewSize = {26, 28};
  CaptureData data;
  describeFileCapture(data, source, initial);

  CaptureEditor e(data, CaptureEditor::CaptureMode::File);
  e.setSuppressSnapshots(true);
  e.resize(640, 480);
  e.show();
  QCoreApplication::processEvents();
  QRectF region(2.25, 7, 17.5, 16);
  e.commitCrop(region);
  int initialIndex = e.operationIndex();
  QVector<QImage> states{source.copy(3, 9, 27, 21)};
  auto button = e.toolbarButtonCenterForTest("rotate-clockwise");
  quint32 seed = 12345;
  auto next = [&]() {
    seed = seed * 1664525U + 1013904223U;
    return modes[(seed >> 16) % 4];
  };
  auto verify = [&](CaptureEditor &ed, int pos) {
    bool ok = QTest::qWaitFor([&] { return !ed.busy_; }, 5000) &&
              ed.operationIndex() == pos + initialIndex &&
              ed.renderCurrentOutput() == states[pos] &&
              ed.selectionInOriginalOrientation() == region;
    if (!ok)
      qWarning() << "Failure at" << pos << "index" << ed.operationIndex()
                 << "initial" << initialIndex << "expected"
                 << states[pos].size() << "actual"
                 << ed.renderCurrentOutput().size() << "region"
                 << ed.selectionInOriginalOrientation();
    return ok;
  };
  for (int i = 1; i <= 137; ++i) {
    auto action = next();
    states.push_back(expected(states.back(), action));
    QTest::mouseClick(&e, Qt::LeftButton, action, button);
    if (i % 17 == 0 && !verify(e, i))
      return false;
  }
  if (!verify(e, 137))
    return false;
  qInfo()
      << "137 mixed operations passed in 17-click bursts at a fractional crop";
  QString path = dir.filePath("mixed.json");
  OperationLog loaded;
  if (!saveOperationLog(path, e.currentOperationLog(), error) ||
      !loadOperationLog(path, loaded, error))
    return false;
  CaptureEditor opened(data, CaptureEditor::CaptureMode::File,
                       QuickOutputMode::None, loaded);
  opened.setSuppressSnapshots(true);
  opened.resize(640, 480);
  opened.show();
  if (!verify(opened, 137))
    return false;
  for (int i = 136; i >= 37; i--) {
    opened.undoEdit();
    if (!verify(opened, i))
      return false;
  }
  opened.undoEdit();
  if (!verify(opened, 37))
    return false;
  qInfo() << "Reopen, 100 individual undos, and enforced undo floor passed";
  for (int i = 38; i <= 95; i++) {
    opened.redoEdit();
    if (!verify(opened, i))
      return false;
  }
  qInfo() << "58 redos passed";
  states.resize(96);
  for (int i = 96; i <= 152; i++) {
    auto action = next();
    states.push_back(expected(states.back(), action));
    QTest::mouseClick(&opened, Qt::LeftButton, action, button);
    if (i % 7 == 0 && !verify(opened, i))
      return false;
  }
  if (!verify(opened, 152))
    return false;
  if (!saveOperationLog(path, opened.currentOperationLog(), error) ||
      !loadOperationLog(path, loaded, error))
    return false;
  if (loaded.ops.size() != 152 + initialIndex ||
      loaded.undoFloor != 52 + initialIndex)
    return false;
  CaptureEditor branched(data, CaptureEditor::CaptureMode::File,
                         QuickOutputMode::None, loaded);
  branched.setSuppressSnapshots(true);
  if (!verify(branched, 152))
    return false;
  for (int i = 151; i >= 52; i--) {
    branched.undoEdit();
    if (!verify(branched, i))
      return false;
  }
  branched.undoEdit();
  if (!verify(branched, 52))
    return false;
  qInfo() << "57 branching edits and 100 more undos after reloading all "
             "matched independent pixel and crop references";
  return true;
}
int main(int argc, char **argv) {
  QTemporaryDir dir;
  for (auto k : {"XDG_RUNTIME_DIR", "XDG_CONFIG_HOME", "XDG_STATE_HOME",
                 "OMASNAP_RECENT_DIR"})
    qputenv(k, dir.path().toUtf8());
  QApplication app(argc, argv);
  QString error;
  return runRotationSmoke(error) ? 0 : 1;
}
