#include "editor.hpp"
#include <QTest>
#include <QApplication>
#include <QNativeGestureEvent>
#include <QTemporaryDir>
bool runTouchpadGestureCheck(QApplication &application, QString &error) {
  CaptureData capture;
  capture.monitor.name = QStringLiteral("TEST");
  capture.monitor.geometry = {0, 0, 800, 600};
  capture.monitor.pixelSize = {800, 600};
  capture.monitor.scale = 1.0;
  capture.source = QImage(800, 600, QImage::Format_ARGB32_Premultiplied);
  capture.source.fill(QColor(40, 120, 220));
  capture.previewSize = capture.source.size();

  CaptureEditor editor(capture);
  editor.setSuppressSnapshots(true);
  editor.resize(800, 600);
  editor.show();
  application.processEvents();
  QTest::mousePress(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(100, 100));
  QTest::mouseMove(&editor, QPoint(650, 470), 20);
  QTest::mouseRelease(&editor, Qt::LeftButton, Qt::NoModifier, QPoint(650, 470));
  application.processEvents();
  QTest::keyClick(&editor, Qt::Key_R);
  application.processEvents();

  const auto swipe = [&](int deltaY, Qt::ScrollPhase phase) {
    QWheelEvent wheel(QPointF(400, 300), QPointF(400, 300), {0, deltaY / 12},
                      {0, deltaY}, Qt::NoButton, Qt::NoModifier, phase, false);
    QApplication::sendEvent(&editor, &wheel);
    application.processEvents();
  };

  auto report=[&](QString label){qInfo().noquote()<<label<<editor.statusForTest();};
  swipe(120,Qt::ScrollBegin);report("first notch:");
  swipe(80,Qt::ScrollUpdate);swipe(0,Qt::ScrollEnd);swipe(0,Qt::ScrollBegin);
  swipe(40,Qt::ScrollUpdate);report("fresh 40:");
  swipe(80,Qt::ScrollBegin);swipe(80,Qt::ScrollUpdate);swipe(80,Qt::ScrollUpdate);report("3 x 80:");
  swipe(240,Qt::ScrollBegin);report("coalesced 240:");
  const qreal fitWidth = editor.editImageRectForTest().width();
  QNativeGestureEvent pinch(Qt::ZoomNativeGesture, QPointingDevice::primaryPointingDevice(),
                            2, QPointF(400, 300), QPointF(400, 300),
                            QPointF(400, 300), 0.5, {}, 0);
  QApplication::sendEvent(&editor, &pinch);
  application.processEvents();
  if (editor.editImageRectForTest().width() < fitWidth * 1.4) {
    error = QStringLiteral("Touchpad pinch did not zoom the view");
    return false;
  }

  qInfo()<<"pinch ratio"<<editor.editImageRectForTest().width()/fitWidth;
  return true;
}
int main(int argc,char**argv){QTemporaryDir tmp;for(auto k:{"XDG_CONFIG_HOME","XDG_RUNTIME_DIR","XDG_STATE_HOME"})qputenv(k,tmp.path().toUtf8());QApplication app(argc,argv);QString e;if(!runTouchpadGestureCheck(app,e)){qInfo()<<e;return 1;}}
