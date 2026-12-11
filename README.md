<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# QWindowKit

**Language:** English | [简体中文](./docs/README.zh-CN.md)

QWindowKit is a cross-platform window customization framework for Qt Widgets and Qt Quick. It replaces the system title bar of a window with a title bar of the application and keeps the system behaviors that depend on the title bar: moving, resizing, the system menu, maximizing on a double click, and the Snap Layout of Windows 11.

## Features

- Custom title bars for Qt Widgets and Qt Quick, with clickable controls inside the title bar.
- Windows 10 and Windows 11 with the system borders and shadow, the Snap Layout, Mica, Mica Alt, acrylic and blur.
- macOS with the native window buttons, vibrancy and the Liquid Glass effects of macOS 26.
- Linux with the X11 and Wayland window managers, including their system menus.
- CMake package, qmake integration files and an MSBuild property sheet.

## Screenshots

| Windows 11 | Windows 10 |
|:--:|:--:|
| ![Windows 11](./docs/images/win11.png) | ![Windows 10](./docs/images/win10.png) |
| **macOS** | **Linux** |
| ![macOS](./docs/images/mac.png) | ![Linux](./docs/images/linux.png) |

## Example

```cpp
auto agent = new QWK::WidgetWindowAgent(window);
agent->setup(window);
agent->setTitleBar(titleBar);
agent->setSystemButton(QWK::WindowAgentBase::Maximize, maximizeButton);
agent->setHitTestVisible(menuBar);
```

The [user manual](./docs/UserManual.md) explains the complete setup for Qt Widgets and Qt Quick.

## Documentation

| Document | Content |
|---|---|
| [User manual](./docs/UserManual.md) \| [用户手册](./docs/UserManual.zh-CN.md) | Building, integration, usage, platform behavior and troubleshooting |
| [API reference](https://stdware.github.io/qwindowkit) | Classes, functions and window attributes |
| [Changelog](./CHANGELOG.md) \| [更新日志](./docs/CHANGELOG.zh-CN.md) | Changes of each release |
| [Development notes](https://github.com/stdware/qwindowkit/blob/main/docs/Development.md) | Conventions and design of the project, for contributors |

## Community

- Discord: <https://discord.gg/grrM4Tmesy>
- QQ group for Chinese users: 876419693

## Acknowledgements

QWindowKit continues the design and part of the code of [FramelessHelper](https://github.com/wangwenx190/framelesshelper) by wangwenx190, whose license is kept in [LICENSES/FramelessHelper-MIT.txt](https://github.com/stdware/qwindowkit/blob/main/LICENSES/FramelessHelper-MIT.txt).

Thanks to [Maplespe](https://github.com/Maplespe) and [zhiyiYo](https://github.com/zhiyiYo).

## License

QWindowKit is licensed under the [Apache License 2.0](https://github.com/stdware/qwindowkit/blob/main/LICENSE).
