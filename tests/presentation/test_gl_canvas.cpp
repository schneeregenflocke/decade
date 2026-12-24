#include <gtest/gtest.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtGui/QClipboard>
#include <QtGui/QEnterEvent>
#include <QtGui/QGuiApplication>
#include <QtTest/QTest>
#include <glm/vec2.hpp>
#include <string>

#include "application/calendar/text_input_event.hpp"
#include "application/calendar/title_text_editor.hpp"
#include "domain/state_topics.hpp"
#include "domain/text_edit_buffer.hpp"
#include "domain/title_config.hpp"
#include "domain/title_config_store.hpp"
#include "graphics/pick_id.hpp"
#include "presentation/gl_canvas.hpp"

namespace {

// The canvas and the title editor behind its keyboard callbacks, wired as the
// binder does it. Keys need no GL context, so the canvas never gets shown.
class GLCanvasKeyboardTest : public testing::Test {
 protected:
  GLCanvasKeyboardTest() {
    TitleConfig config;
    config.SetTitleText("Titel");
    store_.ReceiveTitleConfig(config);
    canvas_.SetEditingQuery([this] { return editor_.IsEditing(); });
    canvas_.SetSelectedTextSource([this] { return editor_.SelectedText(); });
    canvas_.SetTextInputCallback(
        [this](const TextInputEvent& event) { editor_.Handle(event); });
    QGuiApplication::clipboard()->setText("before");
    editor_.Begin(PickId{.kind = PickId::Kind::kTitle, .index = 0});
  }

  void PressCtrl(Qt::Key key) {
    QTest::keyClick(&canvas_, key, Qt::ControlModifier);
  }

  void PlaceCaretAtEnd() {
    editor_.MoveCaret(TextEditBuffer::Direction::kEnd,
                      TextEditBuffer::Selection::kReplace);
  }

  std::string CommittedTitle() {
    editor_.Commit();
    return store_.Get().TitleText();
  }

  static std::string Clipboard() {
    return QGuiApplication::clipboard()->text().toStdString();
  }

 private:
  domain::TitleConfigTopic title_topic_;
  domain::TextEditTopic edit_topic_;
  TitleConfigStore store_{title_topic_};
  TitleTextEditor editor_{store_, edit_topic_};
  GLCanvas canvas_{nullptr};
};

// Lets a test start the canvas the way Qt does. No context is current here.
class StartedCanvas : public GLCanvas {
 public:
  using GLCanvas::GLCanvas;
  using GLCanvas::initializeGL;
};

}  // namespace

TEST_F(GLCanvasKeyboardTest, CutMovesTheSelectionToTheClipboard) {
  PressCtrl(Qt::Key_X);

  EXPECT_EQ(Clipboard(), "Titel");
  EXPECT_EQ(CommittedTitle(), "");
}

// Regression: a cut without a selection deleted the character before the caret.
TEST_F(GLCanvasKeyboardTest, CutWithoutASelectionChangesNothing) {
  PlaceCaretAtEnd();

  PressCtrl(Qt::Key_X);

  EXPECT_EQ(Clipboard(), "before");
  EXPECT_EQ(CommittedTitle(), "Titel");
}

TEST_F(GLCanvasKeyboardTest, CopyLeavesTheTitleAlone) {
  PressCtrl(Qt::Key_C);

  EXPECT_EQ(Clipboard(), "Titel");
  EXPECT_EQ(CommittedTitle(), "Titel");
}

TEST_F(GLCanvasKeyboardTest, CopyWithoutASelectionKeepsTheClipboard) {
  PlaceCaretAtEnd();

  PressCtrl(Qt::Key_C);

  EXPECT_EQ(Clipboard(), "before");
}

TEST_F(GLCanvasKeyboardTest, PasteDropsLineBreaks) {
  QGuiApplication::clipboard()->setText(QString("one\r\ntwo"));

  PressCtrl(Qt::Key_V);

  EXPECT_EQ(CommittedTitle(), "onetwo");
}

// Regression: some platforms run initializeGL within show(), before anybody
// listens, and the failure went unheard.
TEST(GLCanvasTest, AFailureBeforeInitOpenGLStillGetsReported) {
  StartedCanvas canvas(nullptr);
  canvas.initializeGL();

  std::string failure;
  canvas.InitOpenGL(
      [] { ADD_FAILURE() << "ready without a context"; },
      [&failure](const std::string& message) { failure = message; });

  EXPECT_NE(failure, "");
}

TEST(GLCanvasTest, ReportsThePointerLeaving) {
  GLCanvas canvas(nullptr);
  int left = 0;
  canvas.SetPointerLeaveCallback([&left] { ++left; });

  QEvent leave(QEvent::Leave);
  QCoreApplication::sendEvent(&canvas, &leave);

  EXPECT_EQ(left, 1);
}

// A dialogue over the canvas closes, and the pointer is back without a
// movement.
TEST(GLCanvasTest, ReportsWhereThePointerEnters) {
  GLCanvas canvas(nullptr);
  int reported = 0;
  canvas.SetPointerMoveCallback([&reported](glm::vec2) { ++reported; });

  const QPointF position(10, 10);
  QEnterEvent enter(position, position, position);
  QCoreApplication::sendEvent(&canvas, &enter);

  EXPECT_EQ(reported, 1);
}
