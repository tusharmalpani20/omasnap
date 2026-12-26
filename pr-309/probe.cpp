#include "capture.hpp"
#include "png.hpp"
#include "scroll-capture.hpp"
#include <QBuffer>
#include <QFile>
#include <QImage>
#include <cstdio>

int main(int argc, char **argv) {
  if (argc != 2)
    return 1;
  auto report = [&](QString name, const QImage &image) {
    QFile f(QString("%1/%2.png").arg(argv[1], name));
    if (!f.open(QIODevice::WriteOnly) || !writePng(image, f))
      exit(2);
    f.close();
    QImage saved(f.fileName());
    printf("%s %dx%d %d %d\n", qPrintable(name), saved.width(), saved.height(),
           saved.dotsPerMeterX(), saved.dotsPerMeterY());
  };
  for (qreal scale : {1., 1.25, 1.5, 2.}) {
    CaptureData c;
    c.previewSize = {300, 500};
    c.monitor.scale = scale;
    c.monitor.geometry = QRect({}, c.previewSize);
    c.monitor.pixelSize = (QSizeF(c.previewSize) * scale).toSize();
    c.source = QImage(c.monitor.pixelSize, QImage::Format_ARGB32);
    c.source.fill(Qt::cyan);
    report(QString("crop-%1").arg(scale),
           renderCapture(c, QRectF(0, 0, 50.5, 60), {}, BackgroundStyle::None));
    for (QSize extra : {QSize(0, 0), QSize(0, 1), QSize(1, 0), QSize(1, 1)}) {
      QImage img(c.monitor.pixelSize + extra, QImage::Format_ARGB32);
      img.fill(Qt::cyan);
      img.setPixelColor(img.width() - 1, img.height() - 1, Qt::red);
      report(QString("stitch-%1-%2%3")
                 .arg(scale)
                 .arg(extra.width())
                 .arg(extra.height()),
             prepareStitchedCapture(img, scale));
    }
  }
}
