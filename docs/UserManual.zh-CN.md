<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# QWindowKit 用户手册

**语言：** [English](./UserManual.md) | 简体中文

本手册说明如何构建 QWindowKit、如何将其加入应用程序，以及如何以应用程序自己的标题栏替换 Qt Widgets 或 Qt Quick 窗口的系统标题栏。所有类、函数与窗口属性的参考文档由公开头文件生成，发布在 <https://stdware.github.io/qwindowkit>。

## 基本概念

QWindowKit 移除顶层窗口的系统标题栏，使应用程序的控件或 Qt Quick 元素充当标题栏。依赖标题栏的系统行为得以保留：拖动移动、边缘缩放、系统菜单、双击最大化，以及 Windows 11 的贴靠布局（Snap Layout）。

本手册使用以下术语：

- **窗口代理**（window agent）：管理一个窗口的对象。`QWK::WidgetWindowAgent` 管理 `QWidget`，`QWK::QuickWindowAgent` 管理 `QQuickWindow`，后者在 QML 中名为 `WindowAgent`。
- **标题栏**：应用程序通过 `setTitleBar()` 注册的控件或元素。拖动标题栏即移动窗口。
- **系统按钮**：标题栏中具有角色的按钮，例如 `Minimize`、`Maximize` 或 `Close`。角色通过 `setSystemButton()` 注册。
- **命中测试可见元素**（hit-test visible item）：标题栏中接收鼠标输入而不移动窗口的控件，例如菜单栏或搜索框。通过 `setHitTestVisible()` 注册。
- **窗口上下文**（window context）：代理背后的平台实现。QWindowKit 在运行时选择 Windows、macOS、X11 或 Wayland 上下文，没有适用的原生上下文时回退到基于 Qt 事件的上下文。

QWindowKit 由三个库组成：

| 模块 | CMake 目标 | 用途 |
|---|---|---|
| Core | `QWindowKit::Core` | 窗口上下文、窗口属性与 `QWK::StyleAgent` |
| Widgets | `QWindowKit::Widgets` | 用于 Qt Widgets 的 `QWK::WidgetWindowAgent` |
| Quick | `QWindowKit::Quick` | `QWK::QuickWindowAgent` 与 QML 模块 `QWindowKit` |

## 系统要求

| 组件 | 要求 |
|---|---|
| Qt | 5.12 或更高版本。推荐 Qt 5.15.2 或更高版本，以及 Qt 6.6.2 或更高版本。必需 Qt Core 与 Qt Gui，相应模块另需 Qt Widgets 与 Qt Quick。 |
| C++ | C++17 |
| CMake | 3.19 或更高版本 |
| 操作系统 | Windows、macOS 11 或更高版本、Linux |

QWindowKit 使用 Qt 的私有 API。低于推荐版本的 Qt 可能可以编译，但运行时仍可能出现源自 Qt 的缺陷。

Linux 的原生窗口上下文要求 Qt 6。X11 上下文要求 Qt 的 `xcb` 特性；Wayland 上下文要求 Qt 6.5 或更高版本，自 Qt 6.7 起另需 Qt 的 `wayland` 特性。其他 Linux 配置使用 Qt 回退上下文。

本项目的持续集成在 Windows 上以 MSVC、clang-cl 与 MinGW，在 Ubuntu 上以 GCC 与 Clang，在 macOS 上以 Apple Clang 构建并测试 QWindowKit。

## 构建与安装

### 从源码构建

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

在 Windows 上，上述命令在 Visual Studio 的开发者命令提示符或 MSYS2 的 shell 中执行。`CMAKE_PREFIX_PATH` 指向 Qt 的安装目录，例如 `C:/Qt/6.8.1/msvc2022_64`。

未指定 `CMAKE_BUILD_TYPE` 的配置构建 Release 配置。支持 Visual Studio 与 Ninja Multi-Config 等多配置生成器，以 `--config` 选择配置。

### 构建选项

| 选项 | 默认值 | 作用 |
|---|---|---|
| `QWINDOWKIT_BUILD_WIDGETS` | `ON` | 构建 QWKWidgets。 |
| `QWINDOWKIT_BUILD_QUICK` | `OFF` | 构建 QWKQuick。 |
| `QWINDOWKIT_BUILD_STATIC` | `OFF` | 构建静态库而非动态库。 |
| `QWINDOWKIT_BUILD_EXAMPLES` | `OFF` | 构建 `examples/` 中的示例。 |
| `QWINDOWKIT_BUILD_TESTS` | `OFF` | 构建测试，由 CTest 运行。 |
| `QWINDOWKIT_BUILD_DOCUMENTATIONS` | `OFF` | 以 Doxygen 生成参考文档。 |
| `QWINDOWKIT_INSTALL` | `ON` | 添加安装规则。 |
| `QWINDOWKIT_FORCE_QT_WINDOW_CONTEXT` | `OFF` | 在所有平台上使用 Qt 回退上下文，不提供原生特性。 |
| `QWINDOWKIT_ENABLE_WINDOWS_SYSTEM_BORDERS` | `ON` | 保留 Windows 10 与 Windows 11 的系统边框与窗口阴影。 |
| `QWINDOWKIT_ENABLE_STYLE_AGENT` | `ON` | 构建 `QWK::StyleAgent`。 |

QWindowKit 以编译器的最高常规警告等级编译，并将警告视为错误。动态库与可执行程序在 Release 与 MinSizeRel 配置下启用链接时优化与死代码去除。

### 输出目录

构建将库、头文件与生成的集成文件放在 `<构建目录>/out` 下。`QWINDOWKIT_BUILD_DIR` 修改这一根目录。父项目或命令行设置的 `QWINDOWKIT_BUILD_RUNTIME_DIR`、`QWINDOWKIT_BUILD_LIBRARY_DIR`、`QWINDOWKIT_BUILD_INCLUDE_DIR`、`QWINDOWKIT_BUILD_DATA_DIR` 与 `QWINDOWKIT_BUILD_DOC_DIR` 优先于根目录。

### 安装的文件

| 路径 | 内容 |
|---|---|
| `include/QWindowKit/` | 公开头文件，私有头文件位于各 `private/` 子目录中 |
| `lib/` | 库与导入库 |
| `bin/` | Windows 上的 DLL |
| `lib/cmake/QWindowKit/` | CMake 包 |
| `share/QWindowKit/qmake/` | qmake 集成文件 `QWKCore.pri`、`QWKWidgets.pri` 与 `QWKQuick.pri` |
| `share/QWindowKit/msbuild/` | MSBuild 属性表 `QWindowKit.props`，由 MSVC 构建安装 |
| `qml/QWindowKit/` | QML 模块元数据 `qmldir` 与 `QWKQuick.qmltypes`，Qt 6.3 及更高版本安装 |

在 Unix 平台上，安装的库通过相对 RPATH 相互查找，因此安装目录可以整体移动。

## 将 QWindowKit 加入应用程序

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

包通过 `CMAKE_PREFIX_PATH` 或 `QWindowKit_DIR` 查找：

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="/path/to/Qt;/path/to/install"
```

组件为 `Core`、`Widgets` 与 `Quick`。请求的组件未安装时，`find_package()` 失败并列出已安装的组件；缺失的可选组件使 `QWindowKit_<组件>_FOUND` 为假。包将构建时的 Qt 主版本记录在 `QWindowKit_QT_VERSION_MAJOR` 中，应用程序使用相同的主版本。

包含 QWindowKit 源码树的项目改用 `add_subdirectory()` 加入，并链接相同的目标。

### qmake

```qmake
include(/path/to/install/share/QWindowKit/qmake/QWKWidgets.pri)
# Qt Quick：
include(/path/to/install/share/QWindowKit/qmake/QWKQuick.pri)
```

### Visual Studio 与 MSBuild

属性表 `share/QWindowKit/msbuild/QWindowKit.props` 为 Visual Studio 项目添加 QWindowKit 的包含目录、库目录与库：

1. 打开 **视图** > **其他窗口** > **属性管理器**。
2. 右键单击项目，选择 **添加现有属性表...**。
3. 在安装目录的 `share\QWindowKit\msbuild` 中选择 `QWindowKit.props`。

![属性管理器](./images/vs-guide-1.png)

![添加现有属性表](./images/vs-guide-2.png)

![选择 QWindowKit.props](./images/vs-guide-3.png)

Qt 的头文件要求编译选项 `/Zc:__cplusplus` 与 `/permissive-`。由 qmake 生成的项目从 Qt 的 mkspec 获得这两个选项，其他项目在 **C/C++** > **命令行** 中添加。

## Qt Widgets

### 第一个窗口

应用程序在创建 `QApplication` 之前设置 `Qt::AA_DontCreateNativeWidgetSiblings`。未设置该属性时，Qt 会使原生控件的兄弟控件同样成为原生控件，原生子窗口会干扰窗口代理的事件处理。

`main.cpp`：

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

`mainwindow.h`：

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

`mainwindow.cpp`：

```cpp
#include "mainwindow.h"

#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>

#include <QWKWidgets/widgetwindowagent.h>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    // 在窗口显示之前、设置尺寸限制之前安装代理。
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

    // QMainWindow 将菜单控件放在中央控件上方。
    setMenuWidget(titleBar);

    // 先设置标题栏，因为设置标题栏会注销其他所有元素。
    m_agent->setTitleBar(titleBar);
    m_agent->setSystemButton(QWK::WindowAgentBase::Minimize, minimizeButton);
    m_agent->setSystemButton(QWK::WindowAgentBase::Maximize, maximizeButton);
    m_agent->setSystemButton(QWK::WindowAgentBase::Close, closeButton);
    m_agent->setHitTestVisible(menuBar);

    // 角色不执行按钮的动作。
    connect(minimizeButton, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maximizeButton, &QPushButton::clicked, this, [this] {
        isMaximized() ? showNormal() : showMaximized();
    });
    connect(closeButton, &QPushButton::clicked, this, &QWidget::close);
}
```

此时窗口没有系统标题栏，自定义标题栏可以移动窗口，窗口边缘可以缩放窗口。每个需要自定义标题栏的顶层窗口各自拥有一个代理。

### 注册顺序

每次更换标题栏都会注销系统按钮与命中测试可见元素，因此注册在 `setTitleBar()` 之后进行：

```cpp
agent->setTitleBar(newTitleBar);                              // 注销全部注册。
agent->setSystemButton(QWK::WindowAgentBase::Close, closeButton); // 重新注册。
```

系统按钮或命中测试可见元素在移出标题栏之前先注销；标题栏在移出窗口之前先以 `setTitleBar(nullptr)` 移除。信号 `titleBarChanged()` 与 `systemButtonChanged()` 报告每一次变化，包括更换标题栏引起的注销。

### 标题栏中可点击的控件

鼠标不在系统按钮或命中测试可见元素上时，标题栏移动窗口。标题栏中需要点击、文本输入或悬停效果的控件需要注册：

```cpp
agent->setHitTestVisible(searchEdit);
agent->setHitTestVisible(tabBar);
agent->setHitTestVisible(settingsButton);
```

注册一个容器会使其整个区域可点击，包括空白部分。隐藏、禁用或对鼠标透明的控件在该状态下不阻止拖动，恢复可见且启用后无需重新注册即可再次点击。完全透明的控件仍然可点击。完整规则见 `QWK::WindowAgentBase` 的参考文档。

### 窗口按钮

角色将按钮与窗口的系统行为关联，例如鼠标悬停在最大化按钮上时 Windows 11 显示的贴靠布局。按钮的动作由应用程序自行执行，见上文的第一个窗口。

没有最大化按钮提示的窗口不会因双击标题栏而最大化：

```cpp
setWindowFlag(Qt::WindowMaximizeButtonHint, false);
```

固定尺寸的窗口不能通过标题栏缩放或最大化：

```cpp
setFixedSize(640, 420);
```

### 原生子控件

设置了 `Qt::WA_NativeWindow` 的子控件，在其原生窗口创建之前同时设置 `Qt::WA_DontCreateNativeAncestors`，使 Qt 不为其祖先创建原生窗口：

```cpp
videoWidget->setAttribute(Qt::WA_DontCreateNativeAncestors);
videoWidget->setAttribute(Qt::WA_NativeWindow);
```

## Qt Quick

### 注册 QML 类型

应用程序在加载导入 `QWindowKit` 的 QML 文档之前调用 `QWK::registerTypes()`。带透明效果的窗口效果需要 alpha 通道，由 `QQuickWindow::setDefaultAlphaBuffer()` 在创建第一个窗口之前请求。

`main.cpp`：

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

CMake 项目链接 `QWindowKit::Quick`：

```cmake
find_package(Qt6 REQUIRED COMPONENTS Quick)
find_package(QWindowKit REQUIRED COMPONENTS Quick)

qt_add_executable(MyQuickApp main.cpp)
qt_add_qml_module(MyQuickApp URI MyQuickApp VERSION 1.0 QML_FILES Main.qml)
target_link_libraries(MyQuickApp PRIVATE Qt6::Quick QWindowKit::Quick)
```

### 第一个窗口

窗口在安装代理之前保持隐藏，使其从不以系统标题栏出现：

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

注册顺序与可点击控件的规则与 Qt Widgets 相同。标题栏中可点击的控件通过 `windowAgent.setHitTestVisible(item, true)` 注册。不透明度为 0 的元素仍然可点击，命中测试遵循元素及其祖先的变换以及元素的 `containmentMask`。

### QML 工具支持

使用 Qt 6.3 及更高版本时，安装目录包含 `qml/QWindowKit/qmldir` 与 `qml/QWindowKit/QWKQuick.qmltypes`，为 Qt Creator 提供代码补全，并供 `qmllint` 检查。CMake 包将 `QWindowKit_QML_IMPORT_PATH` 设为安装目录中的 `qml` 目录：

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

QWindowKit 不安装 QML 插件，因此应用程序仍需调用 `QWK::registerTypes()`，静态构建同样如此。

## 窗口属性

`setWindowAttribute()` 按名称启用平台特性，平台不支持该属性或该值时返回 `false`。`QWK::WindowAgentBase::setWindowAttribute()` 的参考文档列出了每个属性的值类型与系统要求。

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

原生窗口创建之前设置的属性在窗口创建时生效，并在 Qt 每次重建原生窗口时再次生效。只读属性报告系统度量值，例如 `title-bar-height`：

```cpp
const int height = agent->windowAttribute(QStringLiteral("title-bar-height")).toInt();
```

## Windows

### 材质效果

Mica、Mica Alt、亚克力与窗口背景模糊只在窗口以透明方式绘制的区域可见。Qt Widgets 窗口将背景设为透明，例如通过样式表；Qt Quick 窗口将颜色设为 `"transparent"`：

```cpp
agent->setWindowAttribute(QStringLiteral("mica"), true);
setStyleSheet(QStringLiteral("MainWindow { background: transparent; }"));
```

```qml
window.color = "transparent"
windowAgent.setWindowAttribute("mica", true)
```

这些材质共用窗口的原生背景。在材质之间切换的应用程序先关闭原来的材质，再启用新的材质：

```cpp
for (const auto &name : {"dwm-blur", "acrylic-material", "mica", "mica-alt"})
    agent->setWindowAttribute(QString::fromLatin1(name), false);
agent->setWindowAttribute(QStringLiteral("mica-alt"), true);
```

### 浅色与深色主题

属性 `dark-mode` 将原生窗口框架与进程的菜单切换为深色主题，不改变 Qt 控件的颜色。使用 Qt 6.8 及更高版本时，应用程序另行设置 Qt 的配色方案：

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

`QStyleHints::unsetColorScheme()` 使 Qt 恢复跟随系统主题。`setColorScheme()` 作用于整个应用程序，应用程序显式设置的样式表与颜色保持不变。使用 Qt 6.8 之前的版本时，应用程序通过调色板、样式表或其 Qt Quick Controls 风格的主题机制管理控件的颜色。

### 系统边框

启用 `QWINDOWKIT_ENABLE_WINDOWS_SYSTEM_BORDERS`（默认）时，窗口保留系统的左、右、下边框与阴影。Windows 10 不为这样的窗口绘制上边框，由代理绘制。关闭该选项时，窗口没有系统边框，代理将窗口框架扩展 1 像素以保留 DWM 的阴影。

### 贴靠布局

鼠标悬停在角色为 `Maximize` 的按钮上时，Windows 11 显示贴靠布局。窗口须保留 `Qt::WindowMaximizeButtonHint`。

### 使用 Direct3D 的 Qt Quick

以 Direct3D 11 或 Direct3D 12 渲染的 Qt Quick 窗口，在部分系统上会在上边缘显示一条白线。使用 Qt 6.7 及更高版本时，在创建应用程序对象之前设置以下环境变量可以避免白线：

```cpp
#if defined(Q_OS_WINDOWS) && QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    qputenv("QSG_RHI_BACKEND", "d3d11");
    qputenv("QT_QPA_DISABLE_REDIRECTION_SURFACE", "1");
#endif
```

使用 OpenGL 与 Vulkan 后端时不设置 `QT_QPA_DISABLE_REDIRECTION_SURFACE`。

### 环境变量

| 变量 | 作用 |
|---|---|
| `QWK_DISABLE_FLICKER_WORKAROUND=1` | 关闭用于减轻 Direct3D 与 Vulkan 窗口缩放时闪烁的变通处理。 |

## macOS

### 系统按钮

原生的关闭、最小化与缩放按钮默认保持可见，绘制在窗口内容之上。属性 `no-system-buttons` 隐藏这些按钮：

```cpp
agent->setWindowAttribute(QStringLiteral("no-system-buttons"), true);
```

仅在 macOS 上存在的 `setSystemButtonArea()` 与 `setSystemButtonAreaCallback()` 将原生按钮放置在标题栏的指定区域中。这两个函数属于实验性功能。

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

### 窗口效果

```cpp
agent->setWindowAttribute(QStringLiteral("blur-effect"), QStringLiteral("dark"));

// macOS 26 及更高版本
agent->setWindowAttribute(QStringLiteral("glass-effect"), QStringLiteral("clear"));
agent->setWindowAttribute(QStringLiteral("glass-tint-color"), QColor(255, 255, 255, 46));
```

| 默认 | 玻璃，regular |
|:--:|:--:|
| ![Default](./images/macos/01%20default.png) | ![Glass, regular](./images/macos/02%20glass%20-%20regular.png) |
| **玻璃，clear** | **玻璃，regular，圆角** |
| ![Glass, clear](./images/macos/03%20glass%20-%20clear.png) | ![Glass, regular, rounded](./images/macos/04%20glass%20-%20regular,%20rounded.png) |
| **玻璃，regular，深色着色** | **玻璃，regular，浅色着色** |
| ![Glass, dark tint](./images/macos/05%20glass%20-%20regular,%20dark%20tint.png) | ![Glass, light tint](./images/macos/06%20glass%20-%20regular,%20light%20tint.png) |
| **模糊，dark** | **模糊，light** |
| ![Blur, dark](./images/macos/07%20legacy%20-%20dark%20blur.png) | ![Blur, light](./images/macos/08%20legacy%20-%20light%20blur.png) |

### 标题栏行为

只有当窗口具有 `Qt::WindowMaximizeButtonHint`、不是固定尺寸且不处于全屏模式时，双击自定义标题栏才会最大化或还原窗口。「桌面与程序坞」设置中关于双击标题栏的偏好不适用于自定义标题栏。macOS 没有系统菜单，`showSystemMenu()` 没有作用。

### 环境变量

| 变量 | 作用 |
|---|---|
| `QWK_DISABLE_SAFE_AREA_WORKAROUND=1` | 保留 Qt Widgets 的安全区域边距，该边距会在标题栏上方留出一条空白。 |

## Linux

QWindowKit 在 `xcb` 平台插件下使用 X11 上下文，在 `wayland` 平台插件下使用 Wayland 上下文，Qt 版本要求见「系统要求」一节。两种上下文都通过窗口管理器或合成器移动与缩放窗口，并显示其系统菜单。缩放边框位于窗口内侧，宽 8 像素。Windows 与 macOS 的窗口属性在 Linux 上不存在。

选项 `QWINDOWKIT_FORCE_QT_WINDOW_CONTEXT` 在所有平台上使用 Qt 回退上下文，该上下文通过 Qt 移动与缩放窗口，没有系统菜单。

## 系统主题

`QWK::StyleAgent` 报告操作系统的主题与强调色，并以信号报告其变化。整个应用程序使用一个实例即可：

```cpp
#include <QWKCore/styleagent.h>

auto styleAgent = new QWK::StyleAgent(&app);
QObject::connect(styleAgent, &QWK::StyleAgent::systemThemeChanged, [styleAgent] {
    const bool dark = styleAgent->systemTheme() == QWK::StyleAgent::Dark;
    // 应用程序据此应用主题。
});
```

该类适用于自身不报告配色方案的 Qt 版本。各平台报告的值见参考文档。

## 示例

仓库包含两个示例，由 `-DQWINDOWKIT_BUILD_EXAMPLES=ON` 构建：

| 示例 | 内容 |
|---|---|
| `examples/mainwindow` | 标题栏中带菜单栏的 Qt Widgets 窗口，包含主题切换以及 Windows 与 macOS 的材质和效果 |
| `examples/qml` | 具有相同功能的 Qt Quick 窗口 |

## 故障排查

### 标题栏中的控件不响应鼠标

控件须在 `setTitleBar()` 之后通过 `setHitTestVisible()` 注册。在设置标题栏之前，或在更换标题栏之前所做的注册会被 `setTitleBar()` 移除。

### 不显示贴靠布局

最大化按钮须具有角色 `Maximize`，窗口须具有 `Qt::WindowMaximizeButtonHint`。

### 窗口短暂显示系统标题栏

须在窗口显示之前通过 `setup()` 安装代理。在 QML 中，窗口设置 `visible: false`，并在 `Component.onCompleted` 中于 `setup()` 之后显示。

### 切换回系统标题栏

代理在运行时不能从窗口上移除。需要恢复系统标题栏的应用程序新建一个不安装代理的窗口。`setup()` 之后不以 `QWidget::setWindowFlags()` 修改窗口标志。

### 停靠窗口

`QDockWidget` 不能作为代理的窗口。`setup()` 收到停靠窗口时，调试构建会输出警告。

### 有尺寸上限的窗口最大化

具有最大宽度或最大高度的窗口不应最大化，因为 Qt 可能为这样的窗口在最大化状态下报告错误的几何尺寸。固定尺寸受支持。
