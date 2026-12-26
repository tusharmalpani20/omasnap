#include "output-config.hpp"
#include "pin-expiry.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QDebug>
#include <QSignalSpy>
#include <QTest>
int main(int argc,char**argv){
 QCoreApplication app(argc,argv);QTemporaryDir tmp;
 auto load=[&](const QString& value){
 QString path=tmp.filePath(value+".conf");
 if(value!="missing"){
 QFile f(path);if(!f.open(QIODevice::WriteOnly))qFatal("config");
 f.write("[preview]\nkeep = "+value.toUtf8()+"\n");}
 return loadPreviewKept(path);};
 PinExpiry a(load("missing")),b(load("false")),c(load("true"));
 QSignalSpy x(&a,&PinExpiry::expired),y(&b,&PinExpiry::expired),z(&c,&PinExpiry::expired);
 a.start();b.start();c.start();
 QTest::qWait(8000);
 qInfo()<<"8s expired counts: missing"<<x.count()<<"false"<<y.count()<<"true"<<z.count();
 if(x.count()!=1||y.count()!=1||z.count()!=0||!c.kept())return 1;
 c.setKept(false);QTest::qWait(8000);
 qInfo()<<"8s after unpin: expired count"<<z.count();
 return z.count()!=1;
}
