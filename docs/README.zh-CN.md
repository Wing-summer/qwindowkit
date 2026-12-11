<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# QWindowKit

**语言：** [English](../README.md) | 简体中文

QWindowKit 是面向 Qt Widgets 与 Qt Quick 的跨平台窗口定制框架。它以应用程序的标题栏替换窗口的系统标题栏，并保留依赖标题栏的系统行为：移动、缩放、系统菜单、双击最大化，以及 Windows 11 的贴靠布局。

## 功能

- 适用于 Qt Widgets 与 Qt Quick 的自定义标题栏，标题栏中的控件可以点击。
- Windows 10 与 Windows 11：系统边框与阴影、贴靠布局、Mica、Mica Alt、亚克力与模糊。
- macOS：原生窗口按钮、毛玻璃效果，以及 macOS 26 的 Liquid Glass 效果。
- Linux：X11 与 Wayland 窗口管理器，包括其系统菜单。
- CMake 包、qmake 集成文件与 MSBuild 属性表。

## 截图

| Windows 11 | Windows 10 |
|:--:|:--:|
| ![Windows 11](./images/win11.png) | ![Windows 10](./images/win10.png) |
| **macOS** | **Linux** |
| ![macOS](./images/mac.png) | ![Linux](./images/linux.png) |

## 示例

```cpp
auto agent = new QWK::WidgetWindowAgent(window);
agent->setup(window);
agent->setTitleBar(titleBar);
agent->setSystemButton(QWK::WindowAgentBase::Maximize, maximizeButton);
agent->setHitTestVisible(menuBar);
```

[用户手册](./UserManual.zh-CN.md)说明了 Qt Widgets 与 Qt Quick 的完整用法。

## 文档

| 文档 | 内容 |
|---|---|
| [用户手册](./UserManual.zh-CN.md) \| [User manual](./UserManual.md) | 构建、集成、用法、平台行为与故障排查 |
| [API 参考](https://stdware.github.io/qwindowkit) | 类、函数与窗口属性 |
| [更新日志](./CHANGELOG.zh-CN.md) \| [Changelog](../CHANGELOG.md) | 各版本的变更 |
| [开发说明](https://github.com/stdware/qwindowkit/blob/main/docs/Development.zh-CN.md) | 项目的约定与设计，面向贡献者 |

## 社区

- Discord：<https://discord.gg/grrM4Tmesy>
- QQ 交流群：876419693

## 致谢

QWindowKit 延续了 wangwenx190 的 [FramelessHelper](https://github.com/wangwenx190/framelesshelper) 的设计与部分代码，其许可证保存在 [LICENSES/FramelessHelper-MIT.txt](https://github.com/stdware/qwindowkit/blob/main/LICENSES/FramelessHelper-MIT.txt)。

感谢 [Maplespe](https://github.com/Maplespe) 与 [zhiyiYo](https://github.com/zhiyiYo)。

## 许可证

QWindowKit 以 [Apache License 2.0](https://github.com/stdware/qwindowkit/blob/main/LICENSE) 授权。
