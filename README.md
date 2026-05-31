# 胡闹砖块

## 项目简介

**胡闹砖块** 是一个使用 **C++17 + raylib** 开发的双人打砖块小游戏。游戏支持两名玩家分别控制左右两个挡板，通过反弹小球击碎不同类型的砖块来得分。项目包含菜单、难度选择、指引界面、砖块说明界面、正式游戏界面和结算界面，并使用 CMake 进行工程化构建。

项目特点：

- 使用 raylib 实现窗口、图形绘制、输入检测和音效播放。
- 支持双人对战式打砖块玩法。
- 支持多种砖块类型，例如普通砖块、变向砖块、耐久砖块、移动砖块和变速砖块。
- 支持 P1 / P2 独立计分。
- 根据最后击球玩家归属得分；如果球掉落，则最后击球玩家扣分。
- 包含胜利烟花粒子特效。
- 使用 CMake 将项目整理为较标准的 C++ 工程结构。

---

## 环境要求

### 必需环境

- C++17 或以上
- CMake 3.16 或以上
- raylib

### 资源文件

项目运行需要以下资源文件：

```text
assets/fonts/NotoSansCJKsc-Regular.ttf
assets/sounds/paddle_hit.wav
assets/sounds/brick_hit.wav
assets/sounds/ball_lost.wav
assets/sounds/win.wav
```

如果音效文件缺失，程序中的安全音效加载逻辑会尽量避免直接崩溃，但建议保持资源文件完整。

---

## 项目结构

```text
项目根目录/
├── CMakeLists.txt
├── README.md
├── assets/
│   ├── fonts/
│   │   └── NotoSansCJKsc-Regular.ttf
│   └── sounds/
│       ├── ball_lost.wav
│       ├── brick_hit.wav
│       ├── paddle_hit.wav
│       └── win.wav
├── docs/
│   └── architecture.md
└── src/
    ├── CMakeLists.txt
    ├── main.cpp
    ├── core/
    │   ├── Game.h
    │   ├── Game.cpp
    │   └── CMakeLists.txt
    ├── entities/
    │   ├── Ball.h / Ball.cpp
    │   ├── Paddle.h / Paddle.cpp
    │   ├── Brick.h / Brick.cpp
    │   └── CMakeLists.txt
    ├── effects/
    │   ├── Particle.h / Particle.cpp
    │   └── CMakeLists.txt
    └── resources/
        ├── AudioManager.h / AudioManager.cpp
        ├── FontManager.h / FontManager.cpp
        └── CMakeLists.txt
```

---

## 编译运行

在项目根目录打开终端，执行：

```sh
cmake -S . -B build
cmake --build build
./build/src/brick
```

如果需要启用局域网（ENet）联机支持，先将 ENet 源放在项目外或 `暂时移除/enet-1.3.17`（本仓库示例位置），然后以 `USE_ENET=ON` 重新配置：

```sh
rm -rf build
cmake -S . -B build -DUSE_ENET=ON
cmake --build build
./build/src/brick
```

当前实现的客户端默认连接到 `127.0.0.1:12345`，主机监听 `12345` 端口。菜单中按 `H` 启动主机，按 `C` 作为客户端（需要开启 `USE_ENET` 并在两台机器上运行）。后续可以扩展为在菜单中输入目标 IP。

如果使用 macOS 且通过 Homebrew 安装 raylib，推荐先确认 raylib 是否可用：

```sh
brew list raylib
```

如果遇到 CMake 缓存路径错误，可以删除旧的 build 文件夹后重新构建：

```sh
rm -rf build
cmake -S . -B build
cmake --build build
./build/src/brick
```

---

## 操作说明

### 菜单与界面

| 操作 | 说明 |
|---|---|
| `1` | 选择 Easy 难度 |
| `2` / `Enter` | 选择 Normal 难度 |
| `3` | 选择 Hard 难度 |
| `Space` | 指引界面进入下一步 |
| `B` | 指引界面返回上一页 |
| `R` | 结算界面返回主菜单 |
| `Esc` | 游戏界面返回菜单 / 结算界面退出 |

### 游戏控制

| 玩家 | 控制对象 | 按键 |
|---|---|---|
| P1 | 左方挡板 | `←` / `→` |
| P2 | 右方挡板 | `A` / `D` |

---

## 游戏规则

1. 两名玩家分别控制左右两个挡板。
2. 小球击中挡板后会反弹。
3. 小球击中砖块后，根据砖块类型产生不同效果。
4. 打碎砖块后，根据最后触球玩家给对应玩家加分。
5. 如果小球掉落，则最后触球玩家扣 10 分。
6. 所有砖块被清除后进入胜利结算界面。

---

## 砖块类型说明

| 砖块类型 | 效果 | 分值 |
|---|---|---|
| Normal 普通砖块 | 一击即碎 | +1 |
| Split 变向砖块 | 击碎后小球随机变向 | +5 |
| Tough 耐久砖块 | 需要多次击中才会碎 | +1 |
| Moving 移动砖块 | 左右匀速移动 | +2 |
| Accelerating 变速砖块 | 左右变速移动 | +3 |

---

## 技术亮点

### 1. GameApp 状态机

项目使用 `Screen` 枚举管理菜单、指引、砖块说明、游戏和结算等界面。主循环通过 `updateScreen(float dt)` 根据当前状态分发输入和更新逻辑，使界面跳转更加清晰。

### 2. 物理碰撞与计分归属

小球的位置和速度每帧更新。挡板反弹角度由小球击中挡板的位置决定，击中边缘时反弹角度更大。项目使用 `lastTouchedPlayer` 记录最后触球玩家，用于判断砖块得分和掉球扣分归属。

### 3. 资源管理与烟花特效

项目封装了音效管理和字体管理。音效通过安全加载机制避免资源缺失导致程序崩溃；中文字体通过预加载字符码点保证中文界面渲染。胜利后使用粒子系统绘制烟花动画，增强展示效果。

---

## 常见问题

### 1. 找不到 raylib

请确认 raylib 已安装并能被 CMake 找到。macOS 可以尝试：

```sh
brew install raylib
```

### 2. CMake 提示旧路径错误

如果移动过项目文件夹，旧的 `build` 缓存可能还保存着原路径。解决方法：

```sh
rm -rf build
cmake -S . -B build
cmake --build build
```

### 3. 中文显示异常

请确认中文字体文件存在：

```text
assets/fonts/NotoSansCJKsc-Regular.ttf
```

### 4. 没有音效

请确认音效文件位于：

```text
assets/sounds/
```

---

## 项目名称

胡闹砖块

## 一句话总结

这是一个基于 C++17 和 raylib 的双人打砖块小游戏，重点展示了状态机、物理碰撞、资源管理、粒子特效和 CMake 工程化组织。
