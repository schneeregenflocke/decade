#ifndef WINDOW_SCREENSHOT_HPP
#define WINDOW_SCREENSHOT_HPP

#include <QtCore/QPoint>
#include <QtCore/QSize>
#include <QtGui/QImage>
#include <optional>
#include <string>

class QWidget;

namespace window_screenshot {

// An image laid over the widget capture, together with its place in the window.
// Needed for the GL surface: the widget capture does not draw it, so its
// content must be delivered separately and mounted in.
struct Overlay {
  QImage image;
  QPoint origin;
  QSize size;
};

// Renders the widget tree of a window into a pixmap, mounts the overlay onto it
// and writes the whole as a PNG. The return: empty on success, otherwise
// display-ready, why there is no image.
//
// QWidget::grab() renders the widgets rather than reading the screen, so this
// needs no X11 and works under Wayland too.
[[nodiscard]] std::optional<std::string> SaveWindowPng(
    QWidget& window, const Overlay& overlay, const std::string& file_path);

}  // namespace window_screenshot

#endif  // WINDOW_SCREENSHOT_HPP
