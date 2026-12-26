#include "cli-path.hpp"
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>
int main() {
  QTemporaryDir d;
  if (!d.isValid())
    return 3;
  auto state = d.filePath("state"), alias = d.filePath("alias"),
       physical = d.filePath("disk"), history = physical + "/history",
       safe = d.filePath("disk-new"), safeLink = d.filePath("photos");
  if (!QDir().mkpath(history) || !QDir().mkpath(safe) ||
      !QFile::link(physical, state) || !QFile::link(history, alias) ||
      !QFile::link(safe, safeLink))
    return 2;
  int fails = 0;
  for (auto var : {"XDG_STATE_HOME", "XDG_CACHE_HOME"}) {
    qputenv(var, state.toUtf8());
    for (auto path :
         {physical, history, alias, state + "/history", safe, safeLink}) {
      auto actual = openedImageSaveDirectory(path + "/a.png");
      bool ok = (path == safe || path == safeLink) ? (actual == path)
                                                   : actual.isEmpty();
      printf("%s %s %s %s\n", var,
             qPrintable(QDir(d.path()).relativeFilePath(path)),
             actual.isEmpty() ? "fallback" : "beside", ok ? "pass" : "FAIL");
      fails += !ok;
    }
    qputenv(var, "/");
    fails += !openedImageSaveDirectory(safe + "/a.png").isEmpty();
    qunsetenv(var);
  }
  return fails;
}
