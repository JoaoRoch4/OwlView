// SPDX-License-Identifier: BSD-3-Clause

// The technical info (AppInfo): deviceinfo's lines in their sections, the
// libraries' table (cmake/credits.cmake) as versions and as credits.

#include <QSignalSpy>
#include <QString>
#include <QStringList>
#include <QTest>

#include "appinfo.h"
#include "appversion.h"
#include "credits.h"
#include "inforows.h"

namespace ui = owl::presentation::ui;

namespace {

QStringList labelsOf(const ui::InfoSection& section) {
  QStringList labels;
  for (const ui::InfoRow& row : section.rows) labels.append(row.label);
  return labels;
}

}  // namespace

class TestAppInfo : public QObject {
  Q_OBJECT

 private slots:
  // What a phone says (DeviceInfo.kt, deviceinfo.cpp, gpuformats.cpp).
  void thePhonesLinesFindTheirSections() {
    const QList<ui::InfoSection> sections = ui::AppInfo::sectionsOf(
        {QStringLiteral("phone: OPPO CPH2727 (brand OPPO)"),
         QStringLiteral("chip: QTI SM6115, ABIs arm64-v8a"),
         QStringLiteral("android: Android 16, API 36.0"),
         QStringLiteral("app: com.rocha.owlview, API 36 to 37"),
         QStringLiteral("memory: 5.7 GB, 2.4 GB free"),
         QStringLiteral("storage: 110.0 GB, 40.0 GB free"),
         QStringLiteral("graphics: OpenGL ES 3.2, Vulkan 1.1.0, level 1"),
         QStringLiteral("video decoders: avc 1920x1088"),
         QStringLiteral("cpu: arm64, 4 × 2.11 GHz"),
         QStringLiteral("qt: 6.12.1, built for arm64"),
         QStringLiteral("gpu: Qualcomm Adreno (TM) 610, OpenGL ES 3.2"),
         QStringLiteral("gpu extensions: GL_A GL_B")});
    QStringList titles;
    for (const ui::InfoSection& section : sections) {
      titles.append(section.title);
    }
    QCOMPARE(titles,
             QStringList({QStringLiteral("App"), QStringLiteral("Phone"),
                          QStringLiteral("System"), QStringLiteral("Graphics"),
                          QStringLiteral("Video"),
                          QStringLiteral("GPU extensions")}));
    QCOMPARE(labelsOf(sections.at(1)),
             QStringList({QStringLiteral("Model"), QStringLiteral("Chip"),
                          QStringLiteral("Memory"), QStringLiteral("Storage"),
                          QStringLiteral("CPU")}));
    // Only the first ": " splits.
    QCOMPARE(sections.at(1).rows.at(0).value,
             QStringLiteral("OPPO CPH2727 (brand OPPO)"));
    QVERIFY(!sections.at(3).folded);
    QVERIFY(sections.at(5).folded);
  }

  // A new line of DeviceInfo.kt still shows, under its own name.
  void anUnknownLineIsKept() {
    const QList<ui::InfoSection> sections = ui::AppInfo::sectionsOf(
        {QStringLiteral("battery: 5000 mAh"), QStringLiteral("no value")});
    QCOMPARE(sections.size(), 1);
    QCOMPARE(sections.at(0).title, QStringLiteral("System"));
    QCOMPARE(labelsOf(sections.at(0)), QStringList(QStringLiteral("battery")));
  }

  void theLibrariesTable() {
    const QList<ui::Library> all = ui::librariesOf(
        QStringLiteral("opus\t1.6.1\tBSD-3-Clause\thttps://github.com/xiph/opus"
                       "\nktx\t4.4.2\t\t\nbroken line\n"));
    QCOMPARE(all.size(), 2);
    QCOMPARE(all.at(0).url, QStringLiteral("https://github.com/xiph/opus"));
    QVERIFY(all.at(1).licence.isEmpty());
    const QList<ui::InfoSection> sections = ui::AppInfo::librarySections(all);
    QCOMPARE(sections.size(), 1);
    QVERIFY(sections.at(0).folded);
    QCOMPARE(sections.at(0).rows.at(1).value, QStringLiteral("4.4.2"));
    QVERIFY(ui::AppInfo::librarySections({}).isEmpty());
  }

  // This machine's own, off the GUI thread: the version comes first.
  void gathersThisMachine() {
    ui::AppInfo info;
    QSignalSpy changed(&info, &ui::Info::sectionsChanged);
    info.refresh();
    QVERIFY(info.busy());
    QTRY_COMPARE(changed.count(), 1);
    QVERIFY(!info.busy());
    const ui::InfoSection app = info.sections().front();
    QCOMPARE(app.title, QStringLiteral("App"));
    QCOMPARE(app.rows.at(0).value, owl::core::appversion::version());
    QCOMPARE(labelsOf(app).last(), QStringLiteral("Qt"));
  }
};

QTEST_MAIN(TestAppInfo)
#include "tst_appinfo.moc"
