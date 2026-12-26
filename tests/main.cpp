// The test binary carries its own main instead of linking gtest_main: the
// widget tests need a QApplication, and it has to stand before the first
// widget. The offscreen platform keeps the run headless — CI has no display,
// and on a developer machine a visible window would steal the focus. It stays
// overridable, so a run under a real display can watch what the simulated
// events do.

#include <QtCore/qtenvironmentvariables.h>
#include <gtest/gtest.h>

#include <QtCore/Qt>
#include <QtGui/QWindow>
#include <QtTest/QTest>
#include <QtWidgets/QApplication>
#include <memory>

namespace {

// A simulated Ctrl click presses the key and never lets go of it: Qt holds it
// for pressed until the next event, and a selection in the next test toggles.
class ReleasedKeys : public testing::EmptyTestEventListener {
 public:
  void OnTestStart(const testing::TestInfo& /*test_info*/) override {
    QWindow window;
    QTest::keyRelease(&window, Qt::Key_Control);
  }
};

}  // namespace

int main(int argc, char** argv) {
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
  }
  const QApplication app(argc, argv);
  ::testing::InitGoogleTest(&argc, argv);
  testing::UnitTest::GetInstance()->listeners().Append(
      std::make_unique<ReleasedKeys>().release());
  return RUN_ALL_TESTS();
}
