#include <gtest/gtest.h>

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtCore/Qt>
#include <QtGui/QClipboard>
#include <QtGui/QEnterEvent>
#include <QtGui/QGuiApplication>
#include <QtGui/QMouseEvent>
#include <QtTest/QTest>
#include <QtWidgets/QApplication>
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

// A canvas over one draggable element, reporting what a drag does to it.
class GLCanvasDragTest : public testing::Test {
 protected:
  GLCanvasDragTest() {
    canvas_.SetDragCallbacks(GLCanvas::DragCallbacks{
        .begin = [this](glm::vec2, float) { return hits_element_; },
        .move = [this](glm::vec2) { ++moves_; },
        .finish = [this] { ++finishes_; },
        .cancel = [this] { ++cancels_; },
        .is_on_edge = [this](glm::vec2, float) { return hits_edge_; },
    });
    canvas_.SetClickCallback([this](glm::vec2, bool) { ++clicks_; });
  }

  void Send(QEvent::Type type, double x, Qt::MouseButtons held,
            Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    const QPointF position(x, 10.0);
    const Qt::MouseButton button =
        type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, position, position, button, held, modifiers);
    QCoreApplication::sendEvent(&canvas_, &event);
  }

  void Press(Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
    Send(QEvent::MouseButtonPress, kPressedAt, Qt::LeftButton, modifiers);
  }

  void Move(double x) { Send(QEvent::MouseMove, x, Qt::LeftButton); }

  void Release(double x) { Send(QEvent::MouseButtonRelease, x, Qt::NoButton); }

  static constexpr double kPressedAt = 10.0;

  static double FarAway() {
    return kPressedAt + QApplication::startDragDistance();
  }

  GLCanvas canvas_{nullptr};
  bool hits_element_{true};
  bool hits_edge_{false};
  int moves_{0};
  int finishes_{0};
  int cancels_{0};
  int clicks_{0};
};

// A canvas counting the menus the right button asks for.
class GLCanvasContextMenuTest : public testing::Test {
 protected:
  GLCanvasContextMenuTest() {
    canvas_.SetContextMenuCallback([this](glm::vec2, QPoint) { ++menus_; });
  }

  void Send(QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons held,
            double x = kPressedAt) {
    const QPointF position(x, 10.0);
    QMouseEvent event(type, position, position, button, held, Qt::NoModifier);
    QCoreApplication::sendEvent(&canvas_, &event);
  }

  static constexpr double kPressedAt = 10.0;

  GLCanvas canvas_{nullptr};
  int menus_{0};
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

TEST_F(GLCanvasContextMenuTest, ARightClickAsksOnceForAMenu) {
  Send(QEvent::MouseButtonPress, Qt::RightButton, Qt::RightButton);
  EXPECT_EQ(menus_, 0);
  Send(QEvent::MouseMove, Qt::NoButton, Qt::RightButton, kPressedAt + 1);
  Send(QEvent::MouseButtonRelease, Qt::RightButton, Qt::NoButton,
       kPressedAt + 1);

  EXPECT_EQ(menus_, 1);
}

TEST_F(GLCanvasContextMenuTest, APanWithTheRightButtonAsksForNone) {
  const double far_away = kPressedAt + QApplication::startDragDistance();
  Send(QEvent::MouseButtonPress, Qt::RightButton, Qt::RightButton);
  Send(QEvent::MouseMove, Qt::NoButton, Qt::RightButton, far_away);
  Send(QEvent::MouseMove, Qt::NoButton, Qt::RightButton);
  Send(QEvent::MouseButtonRelease, Qt::RightButton, Qt::NoButton);

  EXPECT_EQ(menus_, 0);
}

TEST_F(GLCanvasContextMenuTest, ARightClickDuringALeftPressAsksForNone) {
  Send(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
  Send(QEvent::MouseButtonPress, Qt::RightButton,
       Qt::LeftButton | Qt::RightButton);
  Send(QEvent::MouseButtonRelease, Qt::RightButton, Qt::LeftButton);

  EXPECT_EQ(menus_, 0);
}

TEST_F(GLCanvasDragTest, AnElementFollowsThePointerUntilTheRelease) {
  Press();
  Move(FarAway());
  Release(FarAway());

  EXPECT_GE(moves_, 1);
  EXPECT_EQ(finishes_, 1);
  EXPECT_EQ(cancels_, 0);
}

TEST_F(GLCanvasDragTest, AClickWithAWobbleMovesNothing) {
  Press();
  Move(kPressedAt + 1);
  Release(kPressedAt + 1);

  EXPECT_EQ(moves_, 0);
  EXPECT_EQ(finishes_, 0);
  EXPECT_EQ(clicks_, 1);
}

TEST_F(GLCanvasDragTest, ADragAndAPanAreNoClicks) {
  Press();
  Move(FarAway());
  Move(kPressedAt);
  Release(kPressedAt);
  hits_element_ = false;
  Press();
  Move(FarAway());
  Release(kPressedAt);

  EXPECT_EQ(clicks_, 0);
}

TEST_F(GLCanvasDragTest, AConsumedPressMakesNoClick) {
  canvas_.SetPrimaryDownCallback([](glm::vec2, bool) { return true; });
  Press();
  Release(kPressedAt);

  EXPECT_EQ(clicks_, 0);
}

// Two quick clicks on a bar select it and take it out again.
TEST_F(GLCanvasDragTest, ADoubleClickLeftOverIsASecondClick) {
  bool consumed = false;
  canvas_.SetDoubleClickCallback([&consumed](glm::vec2) { return consumed; });
  Send(QEvent::MouseButtonDblClick, kPressedAt, Qt::LeftButton);
  Release(kPressedAt);
  EXPECT_EQ(clicks_, 1);

  consumed = true;
  Send(QEvent::MouseButtonDblClick, kPressedAt, Qt::LeftButton);
  Release(kPressedAt);
  EXPECT_EQ(clicks_, 1);
}

TEST_F(GLCanvasDragTest, EscapeCancelsUntilTheRelease) {
  Press();
  Move(FarAway());
  QTest::keyClick(&canvas_, Qt::Key_Escape);
  const int moves = moves_;
  Move(FarAway() + 10);
  Release(FarAway() + 10);

  EXPECT_EQ(moves_, moves);
  EXPECT_EQ(finishes_, 0);
  EXPECT_EQ(clicks_, 0);
  EXPECT_GE(cancels_, 1);
}

TEST_F(GLCanvasDragTest, AMissedReleaseCancels) {
  Press();
  Move(FarAway());
  Send(QEvent::MouseMove, FarAway(), Qt::NoButton);

  EXPECT_EQ(finishes_, 0);
  EXPECT_EQ(cancels_, 1);
}

TEST_F(GLCanvasDragTest, ShiftAndEmptyGroundDragNoElement) {
  Press(Qt::ShiftModifier);
  Move(FarAway());
  Release(FarAway());
  hits_element_ = false;
  Press();
  Move(FarAway());
  Release(FarAway());

  EXPECT_EQ(moves_, 0);
}

TEST_F(GLCanvasDragTest, TheCursorTellsAnEdge) {
  hits_edge_ = true;
  Send(QEvent::MouseMove, kPressedAt, Qt::NoButton);
  EXPECT_EQ(canvas_.cursor().shape(), Qt::SizeHorCursor);

  hits_edge_ = false;
  Send(QEvent::MouseMove, kPressedAt, Qt::NoButton);
  EXPECT_EQ(canvas_.cursor().shape(), Qt::ArrowCursor);
}
