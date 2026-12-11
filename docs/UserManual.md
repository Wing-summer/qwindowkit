<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# QWindowKit User Manual

**Language:** English | [简体中文](./UserManual.zh-CN.md)

This manual explains how to build QWindowKit, how to add it to an application, and how to replace the system title bar of a Qt Widgets or Qt Quick window with a title bar of the application. The reference documentation of every class, function and window attribute is generated from the public headers and published at <https://stdware.github.io/qwindowkit>.

## Concepts

QWindowKit removes the system title bar of a top-level window and lets a widget or a Qt Quick item of the application act as the title bar. The window keeps the system behaviors that depend on the title bar: moving by dragging, resizing at the edges, the system menu, maximizing on a double click, and the Snap Layout of Windows 11.

The following terms are used throughout this manual:

- **Window agent**: the object that manages one window. `QWK::WidgetWindowAgent` manages a `QWidget`, and `QWK::QuickWindowAgent`, available in QML as `WindowAgent`, manages a `QQuickWindow`.
- **Title bar**: the widget or item that the application registers with `setTitleBar()`. Dragging the title bar moves the window.
- **System button**: a button inside the title bar that has a role, such as `Minimize`, `Maximize` or `Close`. The role is registered with `setSystemButton()`.
- **Hit-test visible item**: a control inside the title bar that receives the mouse input instead of moving the window, such as a menu bar or a search field. It is registered with `setHitTestVisible()`.
- **Window context**: the platform implementation behind the agent. QWindowKit selects the Windows, macOS, X11 or Wayland context at run time and falls back to a context based on Qt events if no native context applies.

QWindowKit consists of three libraries:

| Module | CMake target | Purpose |
|---|---|---|
| Core | `QWindowKit::Core` | Window contexts, window attributes and `QWK::StyleAgent` |
| Widgets | `QWindowKit::Widgets` | `QWK::WidgetWindowAgent` for Qt Widgets |
| Quick | `QWindowKit::Quick` | `QWK::QuickWindowAgent` and the QML module `QWindowKit` |

## Requirements

| Component | Requirement |
|---|---|
| Qt | 5.12 or later. Qt 5.15.2 or later and Qt 6.6.2 or later are recommended. Qt Core and Qt Gui are required, Qt Widgets and Qt Quick for the corresponding modules. |
| C++ | C++17 |
| CMake | 3.19 or later |
| Operating system | Windows, macOS 11 or later, Linux |

QWindowKit uses private APIs of Qt. A Qt version older than the recommended versions can compile and still show defects at run time that originate in Qt.

The native window contexts of Linux require Qt 6. The X11 context requires the `xcb` feature of Qt, and the Wayland context requires Qt 6.5 or later and, from Qt 6.7 on, the `wayland` feature of Qt. Other Linux configurations use the Qt fallback context.

The continuous integration of the project builds and tests QWindowKit with MSVC, clang-cl and MinGW on Windows, with GCC and Clang on Ubuntu, and with Apple Clang on macOS.

## Building and Installing

### Building From Source

```sh
git clone https://github.com/stdware/qwindowkit
cd qwindowkit

cmake -S . -B build \
    -DCMAKE_PREFIX_PATH=/path/to/Qt \
    -DCMAKE_INSTALL_PREFIX=/path/to/install \
    -DQWINDOWKIT_BUILD_QUICK=ON

cmake --build build --config Release
cmake --install build --config Release
```

On Windows, the same commands run in a developer command prompt of Visual Studio or in a shell of MSYS2. `CMAKE_PREFIX_PATH` points to the Qt installation, for example `C:/Qt/6.8.1/msvc2022_64`.

A configuration without `CMAKE_BUILD_TYPE` builds the Release configuration. Multi-configuration generators, such as Visual Studio and Ninja Multi-Config, are supported and select the configuration with `--config`.

### Build Options

| Option | Default | Effect |
|---|---|---|
| `QWINDOWKIT_BUILD_WIDGETS` | `ON` | Builds QWKWidgets. |
| `QWINDOWKIT_BUILD_QUICK` | `OFF` | Builds QWKQuick. |
| `QWINDOWKIT_BUILD_STATIC` | `OFF` | Builds static libraries instead of shared libraries. |
| `QWINDOWKIT_BUILD_EXAMPLES` | `OFF` | Builds the examples in `examples/`. |
| `QWINDOWKIT_BUILD_TESTS` | `OFF` | Builds the tests, which CTest runs. |
| `QWINDOWKIT_BUILD_DOCUMENTATIONS` | `OFF` | Generates the reference documentation with Doxygen. |
| `QWINDOWKIT_INSTALL` | `ON` | Adds the installation rules. |
| `QWINDOWKIT_FORCE_QT_WINDOW_CONTEXT` | `OFF` | Uses the Qt fallback context on every platform, without native features. |
| `QWINDOWKIT_ENABLE_WINDOWS_SYSTEM_BORDERS` | `ON` | Keeps the system borders and the frame shadow of Windows 10 and Windows 11. |
| `QWINDOWKIT_ENABLE_STYLE_AGENT` | `ON` | Builds `QWK::StyleAgent`. |

The build compiles QWindowKit with the highest regular warning level of the compiler and treats warnings as errors. Shared libraries and executables are built with link-time optimization and dead code elimination in the Release and MinSizeRel configurations.

### Output Directories

The build places the libraries, the headers and the generated integration files under `<build directory>/out`. `QWINDOWKIT_BUILD_DIR` changes this root. The individual directories `QWINDOWKIT_BUILD_RUNTIME_DIR`, `QWINDOWKIT_BUILD_LIBRARY_DIR`, `QWINDOWKIT_BUILD_INCLUDE_DIR`, `QWINDOWKIT_BUILD_DATA_DIR` and `QWINDOWKIT_BUILD_DOC_DIR` take precedence over the root if a parent project or the command line sets them.

### Installed Files

| Path | Content |
|---|---|
| `include/QWindowKit/` | Public headers, with the private headers in `private/` subdirectories |
| `lib/` | Libraries and import libraries |
| `bin/` | DLLs on Windows |
| `lib/cmake/QWindowKit/` | CMake package |
| `share/QWindowKit/qmake/` | qmake integration files `QWKCore.pri`, `QWKWidgets.pri` and `QWKQuick.pri` |
| `share/QWindowKit/msbuild/` | MSBuild property sheet `QWindowKit.props`, installed by builds with MSVC |
| `qml/QWindowKit/` | QML module metadata `qmldir` and `QWKQuick.qmltypes`, installed with Qt 6.3 and later |

On Unix platforms, the installed libraries find each other through a relative RPATH, therefore the installation directory can be moved as a whole.

## Adding QWindowKit to an Application

### CMake

```cmake
cmake_minimum_required(VERSION 3.19)
project(MyApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(QWindowKit REQUIRED COMPONENTS Widgets)

add_executable(MyApp main.cpp mainwindow.cpp mainwindow.h)
set_target_properties(MyApp PROPERTIES AUTOMOC ON)
target_link_libraries(MyApp PRIVATE Qt6::Widgets QWindowKit::Widgets)
```

The package is found through `CMAKE_PREFIX_PATH` or `QWindowKit_DIR`:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="/path/to/Qt;/path/to/install"
```

The components are `Core`, `Widgets` and `Quick`. A requested component that the installation does not contain makes `find_package()` fail with a list of the installed components, and an optional component that is missing leaves `QWindowKit_<component>_FOUND` false. The package records the Qt major version of the build in `QWindowKit_QT_VERSION_MAJOR`, and the application uses the same major version.

A project that contains the source tree of QWindowKit adds it with `add_subdirectory()` instead and links the same targets.

### qmake

```qmake
include(/path/to/install/share/QWindowKit/qmake/QWKWidgets.pri)
# For Qt Quick:
include(/path/to/install/share/QWindowKit/qmake/QWKQuick.pri)
```

### Visual Studio and MSBuild

The property sheet `share/QWindowKit/msbuild/QWindowKit.props` adds the include directory, the library directory and the libraries of QWindowKit to a project of Visual Studio:

1. Open **View** > **Other Windows** > **Property Manager**.
2. Right-click the project and select **Add Existing Property Sheet...**.
3. Select `QWindowKit.props` in `share\QWindowKit\msbuild` of the installation directory.

![Property Manager](./images/vs-guide-1.png)

![Add Existing Property Sheet](./images/vs-guide-2.png)

![Selection of QWindowKit.props](./images/vs-guide-3.png)

The headers of Qt require the compiler options `/Zc:__cplusplus` and `/permissive-`. A project generated by qmake receives both options from the mkspec of Qt. Another project adds them under **C/C++** > **Command Line**.

## Qt Widgets

### First Window

The application sets `Qt::AA_DontCreateNativeWidgetSiblings` before it creates `QApplication`. Without the attribute, Qt makes the siblings of a native widget native as well, and native child windows interfere with the event handling of the window agent.

`main.cpp`:

```cpp
#include <QtWidgets/QApplication>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QCoreApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
    QApplication app(argc, argv);

    MainWindow window;
    window.resize(900, 600);
    window.show();
    return app.exec();
}
```

`mainwindow.h`:

```cpp
#pragma once

#include <QtWidgets/QMainWindow>

namespace QWK {
    class WidgetWindowAgent;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void installTitleBar();

    QWK::WidgetWindowAgent *m_agent = nullptr;
};
```

`mainwindow.cpp`:

```cpp
#include "mainwindow.h"

#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>

#include <QWKWidgets/widgetwindowagent.h>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    // The agent is installed before the window is shown and before size constraints are set.
    m_agent = new QWK::WidgetWindowAgent(this);
    m_agent->setup(this);

    installTitleBar();
    setCentralWidget(new QLabel(tr("Content"), this));
}

void MainWindow::installTitleBar()
{
    auto titleBar = new QWidget(this);
    titleBar->setFixedHeight(36);

    auto menuBar = new QMenuBar(titleBar);
    menuBar->addMenu(tr("&File"))->addAction(tr("E&xit"), this, &QWidget::close);

    auto title = new QLabel(windowTitle(), titleBar);
    auto minimizeButton = new QPushButton(QStringLiteral("_"), titleBar);
    auto maximizeButton = new QPushButton(QStringLiteral("[]"), titleBar);
    auto closeButton = new QPushButton(QStringLiteral("X"), titleBar);

    auto layout = new QHBoxLayout(titleBar);
    layout->setContentsMargins(8, 0, 0, 0);
    layout->addWidget(menuBar);
    layout->addWidget(title, 1);
    layout->addWidget(minimizeButton);
    layout->addWidget(maximizeButton);
    layout->addWidget(closeButton);

    // QMainWindow places the menu widget above the central widget.
    setMenuWidget(titleBar);

    // The title bar is set first, because setting it unregisters all other items.
    m_agent->setTitleBar(titleBar);
    m_agent->setSystemButton(QWK::WindowAgentBase::Minimize, minimizeButton);
    m_agent->setSystemButton(QWK::WindowAgentBase::Maximize, maximizeButton);
    m_agent->setSystemButton(QWK::WindowAgentBase::Close, closeButton);
    m_agent->setHitTestVisible(menuBar);

    // The roles do not perform the actions of the buttons.
    connect(minimizeButton, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maximizeButton, &QPushButton::clicked, this, [this] {
        isMaximized() ? showNormal() : showMaximized();
    });
    connect(closeButton, &QPushButton::clicked, this, &QWidget::close);
}
```

The window now has no system title bar, the custom title bar moves the window, and the window edges resize the window. Every top-level window that needs a custom title bar has an agent of its own.

### Order of the Registrations

Every change of the title bar unregisters the system buttons and the hit-test visible items. The registrations therefore follow `setTitleBar()`:

```cpp
agent->setTitleBar(newTitleBar);                              // Unregisters everything.
agent->setSystemButton(QWK::WindowAgentBase::Close, closeButton); // Registers again.
```

A system button or a hit-test visible item is unregistered before it is moved out of the title bar, and the title bar is removed with `setTitleBar(nullptr)` before it is moved out of the window. The signals `titleBarChanged()` and `systemButtonChanged()` report every change, also the unregistrations caused by a new title bar.

### Clickable Controls in the Title Bar

The title bar moves the window wherever the mouse is not over a system button or a hit-test visible item. A control that needs clicks, text input or hover effects inside the title bar is registered:

```cpp
agent->setHitTestVisible(searchEdit);
agent->setHitTestVisible(tabBar);
agent->setHitTestVisible(settingsButton);
```

Registering a container makes its whole area clickable, including the empty parts. A hidden, disabled or mouse-transparent control does not block dragging while it is in that state, and it becomes clickable again once it is visible and enabled, without a new registration. A fully transparent control remains clickable. The complete rules are part of the reference documentation of `QWK::WindowAgentBase`.

### Window Buttons

The roles connect the buttons to the system behavior of the window, such as the Snap Layout that Windows 11 shows when the mouse hovers over the maximize button. The application performs the actions itself, as in the first window above.

A window without a maximize button hint is not maximized by a double click on the title bar:

```cpp
setWindowFlag(Qt::WindowMaximizeButtonHint, false);
```

A window with a fixed size cannot be resized or maximized by the title bar:

```cpp
setFixedSize(640, 420);
```

### Native Child Widgets

A child widget with `Qt::WA_NativeWindow` also sets `Qt::WA_DontCreateNativeAncestors` before its native window is created, so that Qt does not create native windows for its ancestors:

```cpp
videoWidget->setAttribute(Qt::WA_DontCreateNativeAncestors);
videoWidget->setAttribute(Qt::WA_NativeWindow);
```

## Qt Quick

### Registration of the QML Types

The application calls `QWK::registerTypes()` before it loads a QML document that imports `QWindowKit`. Window effects with transparency require an alpha channel, which `QQuickWindow::setDefaultAlphaBuffer()` requests before the first window is created.

`main.cpp`:

```cpp
#include <QtGui/QGuiApplication>
#include <QtQml/QQmlApplicationEngine>
#include <QtQuick/QQuickWindow>

#include <QWKQuick/qwkquickglobal.h>

int main(int argc, char *argv[])
{
    QQuickWindow::setDefaultAlphaBuffer(true);
    QGuiApplication app(argc, argv);

    QQmlApplicationEngine engine;
    QWK::registerTypes(&engine);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
```

The CMake project links `QWindowKit::Quick`:

```cmake
find_package(Qt6 REQUIRED COMPONENTS Quick)
find_package(QWindowKit REQUIRED COMPONENTS Quick)

qt_add_executable(MyQuickApp main.cpp)
qt_add_qml_module(MyQuickApp URI MyQuickApp VERSION 1.0 QML_FILES Main.qml)
target_link_libraries(MyQuickApp PRIVATE Qt6::Quick QWindowKit::Quick)
```

### First Window

The window stays hidden until the agent is installed, so that it never appears with the system title bar:

```qml
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QWindowKit 1.0

Window {
    id: window
    width: 900
    height: 600
    visible: false

    WindowAgent {
        id: windowAgent
    }

    Rectangle {
        id: titleBar
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: 36
        color: "#2b2f3a"

        RowLayout {
            anchors.fill: parent
            spacing: 0

            Text {
                Layout.fillWidth: true
                Layout.leftMargin: 12
                text: window.title
                color: "white"
            }
            Button { id: minimizeButton; text: "_"; onClicked: window.showMinimized() }
            Button {
                id: maximizeButton
                text: "[]"
                onClicked: window.visibility === Window.Maximized ? window.showNormal()
                                                                  : window.showMaximized()
            }
            Button { id: closeButton; text: "X"; onClicked: window.close() }
        }
    }

    Component.onCompleted: {
        windowAgent.setup(window)
        windowAgent.setTitleBar(titleBar)
        windowAgent.setSystemButton(WindowAgent.Minimize, minimizeButton)
        windowAgent.setSystemButton(WindowAgent.Maximize, maximizeButton)
        windowAgent.setSystemButton(WindowAgent.Close, closeButton)
        window.visible = true
    }
}
```

The rules for the order of the registrations and for clickable controls are the same as in Qt Widgets. A clickable control in the title bar is registered with `windowAgent.setHitTestVisible(item, true)`. An item with opacity 0 remains clickable, and the hit tests follow the transforms of an item and its ancestors and its `containmentMask`.

### QML Tooling

With Qt 6.3 and later, the installation contains `qml/QWindowKit/qmldir` and `qml/QWindowKit/QWKQuick.qmltypes`, which provide completion in Qt Creator and the checks of `qmllint`. The CMake package sets `QWindowKit_QML_IMPORT_PATH` to the `qml` directory of the installation:

```cmake
list(APPEND QML_IMPORT_PATH "${QWindowKit_QML_IMPORT_PATH}")
list(REMOVE_DUPLICATES QML_IMPORT_PATH)
set(QML_IMPORT_PATH "${QML_IMPORT_PATH}" CACHE STRING "QML import paths" FORCE)

qt_add_qml_module(MyQuickApp
    URI MyQuickApp
    QML_FILES Main.qml
    IMPORT_PATH "${QWindowKit_QML_IMPORT_PATH}"
)
```

```sh
qmllint -I /path/to/install/qml Main.qml
```

QWindowKit installs no QML plugin, therefore the application still calls `QWK::registerTypes()`, also in static builds.

## Window Attributes

`setWindowAttribute()` enables platform-specific features by name and returns `false` if the platform does not support the attribute or the value. The reference documentation of `QWK::WindowAgentBase::setWindowAttribute()` lists every attribute with its value type and system requirement.

```cpp
// Windows 11
agent->setWindowAttribute(QStringLiteral("mica"), true);
agent->setWindowAttribute(QStringLiteral("dwm-border-color"), QColor("#3367d6"));

// macOS
agent->setWindowAttribute(QStringLiteral("glass-effect"), QStringLiteral("regular"));
agent->setWindowAttribute(QStringLiteral("glass-corner-radius"), 12.0);
```

```qml
Component.onCompleted: {
    windowAgent.setup(window)
    windowAgent.setWindowAttribute("dark-mode", true)
}
```

Attributes set before the native window exists are applied when it is created, and again whenever Qt recreates it. Read-only attributes, such as `title-bar-height`, report system metrics:

```cpp
const int height = agent->windowAttribute(QStringLiteral("title-bar-height")).toInt();
```

## Windows

### Materials

The materials Mica, Mica Alt, acrylic and the blur behind the window are visible only where the window paints transparently. A Qt Widgets window makes its background transparent, for example with a style sheet, and a Qt Quick window sets its color to `"transparent"`:

```cpp
agent->setWindowAttribute(QStringLiteral("mica"), true);
setStyleSheet(QStringLiteral("MainWindow { background: transparent; }"));
```

```qml
window.color = "transparent"
windowAgent.setWindowAttribute("mica", true)
```

The materials share the native backdrop of the window. An application that switches between them disables the previous material before it enables the next one:

```cpp
for (const auto &name : {"dwm-blur", "acrylic-material", "mica", "mica-alt"})
    agent->setWindowAttribute(QString::fromLatin1(name), false);
agent->setWindowAttribute(QStringLiteral("mica-alt"), true);
```

### Light and Dark Themes

The attribute `dark-mode` switches the native frame and the menus of the process to the dark theme. It does not change the colors of Qt controls. With Qt 6.8 and later, the application sets the color scheme of Qt separately:

```cpp
#include <QtGui/QStyleHints>

void applyTheme(QWK::WidgetWindowAgent *agent, bool dark)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark
                                                       : Qt::ColorScheme::Light);
#endif
    agent->setWindowAttribute(QStringLiteral("dark-mode"), dark);
}
```

`QStyleHints::unsetColorScheme()` returns Qt to the system theme. `setColorScheme()` applies to the whole application, and style sheets and colors that the application sets explicitly remain unchanged. With Qt versions before 6.8, the application manages the colors of its controls through palettes, style sheets or the theme of its Qt Quick Controls style.

### System Borders

With `QWINDOWKIT_ENABLE_WINDOWS_SYSTEM_BORDERS`, which is the default, the window keeps the left, right and bottom borders and the shadow of the system. Windows 10 draws no top border for such a window, and the agent paints it. Without the option, the window has no system borders, and the agent extends the frame by 1 pixel so that the shadow of DWM remains.

### Snap Layout

Windows 11 shows the Snap Layout when the mouse hovers over the button that has the role `Maximize`. The window keeps `Qt::WindowMaximizeButtonHint`.

### Qt Quick With Direct3D

A Qt Quick window that renders with Direct3D 11 or Direct3D 12 can show a white line at its top edge on some systems. With Qt 6.7 and later, the following environment variables, set before the application object is created, avoid the line:

```cpp
#if defined(Q_OS_WINDOWS) && QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    qputenv("QSG_RHI_BACKEND", "d3d11");
    qputenv("QT_QPA_DISABLE_REDIRECTION_SURFACE", "1");
#endif
```

`QT_QPA_DISABLE_REDIRECTION_SURFACE` is not set for the OpenGL and Vulkan backends.

### Environment Variables

| Variable | Effect |
|---|---|
| `QWK_DISABLE_FLICKER_WORKAROUND=1` | Disables the workaround that reduces the flicker of Direct3D and Vulkan windows during resizing. |

## macOS

### System Buttons

The native close, minimize and zoom buttons remain visible by default and are drawn above the content of the window. The attribute `no-system-buttons` hides them:

```cpp
agent->setWindowAttribute(QStringLiteral("no-system-buttons"), true);
```

The functions `setSystemButtonArea()` and `setSystemButtonAreaCallback()`, which exist on macOS only, place the native buttons in an area of the title bar. The functions are experimental.

```cpp
#ifdef Q_OS_MACOS
    auto buttonArea = new QWidget(titleBar);
    buttonArea->setFixedSize(72, 36);
    titleBarLayout->insertWidget(0, buttonArea);
    agent->setSystemButtonArea(buttonArea);
#endif
```

```qml
Item {
    id: buttonArea
    width: 72
    height: titleBar.height
}

Component.onCompleted: {
    if (Qt.platform.os === "osx")
        windowAgent.setSystemButtonArea(buttonArea)
}
```

### Effects

```cpp
agent->setWindowAttribute(QStringLiteral("blur-effect"), QStringLiteral("dark"));

// macOS 26 and later
agent->setWindowAttribute(QStringLiteral("glass-effect"), QStringLiteral("clear"));
agent->setWindowAttribute(QStringLiteral("glass-tint-color"), QColor(255, 255, 255, 46));
```

| Default | Glass, regular |
|:--:|:--:|
| ![Default](./images/macos/01%20default.png) | ![Glass, regular](./images/macos/02%20glass%20-%20regular.png) |
| **Glass, clear** | **Glass, regular, rounded** |
| ![Glass, clear](./images/macos/03%20glass%20-%20clear.png) | ![Glass, regular, rounded](./images/macos/04%20glass%20-%20regular,%20rounded.png) |
| **Glass, regular, dark tint** | **Glass, regular, light tint** |
| ![Glass, dark tint](./images/macos/05%20glass%20-%20regular,%20dark%20tint.png) | ![Glass, light tint](./images/macos/06%20glass%20-%20regular,%20light%20tint.png) |
| **Blur, dark** | **Blur, light** |
| ![Blur, dark](./images/macos/07%20legacy%20-%20dark%20blur.png) | ![Blur, light](./images/macos/08%20legacy%20-%20light%20blur.png) |

### Title Bar Behavior

A double click on the custom title bar maximizes or restores the window only if the window has `Qt::WindowMaximizeButtonHint`, is not of a fixed size and is not in full screen mode. The preference of the Desktop & Dock settings for double clicks on title bars does not apply to the custom title bar. macOS has no system menu, and `showSystemMenu()` has no effect.

### Environment Variables

| Variable | Effect |
|---|---|
| `QWK_DISABLE_SAFE_AREA_WORKAROUND=1` | Keeps the safe-area margins of Qt Widgets, which otherwise leave an empty strip above the title bar. |

## Linux

QWindowKit uses the X11 context with the `xcb` platform plugin and the Wayland context with the `wayland` platform plugin, under the Qt requirements listed in the section Requirements. Both contexts move and resize the window through the window manager or the compositor and show its system menu. The resize border is 8 pixels wide inside the window. The window attributes of Windows and macOS do not exist on Linux.

The option `QWINDOWKIT_FORCE_QT_WINDOW_CONTEXT` uses the Qt fallback context on every platform, which moves and resizes the window through Qt and has no system menu.

## System Theme

`QWK::StyleAgent` reports the theme and the accent color of the operating system, together with signals for their changes. One instance serves the whole application:

```cpp
#include <QWKCore/styleagent.h>

auto styleAgent = new QWK::StyleAgent(&app);
QObject::connect(styleAgent, &QWK::StyleAgent::systemThemeChanged, [styleAgent] {
    const bool dark = styleAgent->systemTheme() == QWK::StyleAgent::Dark;
    // Applies the theme of the application.
});
```

The class is useful with Qt versions that do not report the color scheme themselves. The reference documentation lists the values that each platform reports.

## Examples

The repository contains two examples, which `-DQWINDOWKIT_BUILD_EXAMPLES=ON` builds:

| Example | Content |
|---|---|
| `examples/mainwindow` | Qt Widgets window with a menu bar in the title bar, themes, and the materials and effects of Windows and macOS |
| `examples/qml` | Qt Quick window with the same features |

## Troubleshooting

### Controls in the Title Bar Do Not React to the Mouse

The control is registered with `setHitTestVisible()` after `setTitleBar()`. A registration made before the title bar was set, or before the title bar was replaced, is removed by `setTitleBar()`.

### The Snap Layout Does Not Appear

The maximize button has the role `Maximize`, and the window has `Qt::WindowMaximizeButtonHint`.

### The Window Shows the System Title Bar Briefly

The agent is installed with `setup()` before the window is shown. In QML, the window has `visible: false` and is shown in `Component.onCompleted` after `setup()`.

### Switching Back to the System Title Bar

An agent cannot be removed from a window at run time. An application that needs the system title bar again creates a new window without an agent. After `setup()`, the window flags are not changed with `QWidget::setWindowFlags()`.

### Dock Widgets

`QDockWidget` is not supported as a window of an agent. Debug builds print a warning if `setup()` receives a dock widget.

### Maximized Windows With Size Limits

A window with a maximum width or a maximum height is not maximized, because Qt can report an incorrect geometry for such a window in the maximized state. A fixed size is supported.
