# 胡闹砖块 — 项目架构文档

> 一个基于 raylib 的 C++17 双人打砖块游戏

---

## 一、整体架构总览

### 1.1 模块分层图

```mermaid
graph TB
    subgraph "入口层"
        MAIN[main.cpp]
    end

    subgraph "核心逻辑层 core"
        GA[GameApp<br/>游戏主控制器]
        GS[GameState<br/>全局状态快照]
    end

    subgraph "实体数据层 entities"
        B[Ball<br/>球]
        P[Paddle<br/>挡板]
        BR[Brick<br/>砖块]
    end

    subgraph "特效层 effects"
        PT[Particle<br/>粒子]
        FW[Fireworks<br/>烟花系统]
    end

    subgraph "资源管理层 resources"
        AM[AudioManager<br/>音效管理器]
        FM[FontManager<br/>字体管理器]
    end

    subgraph "外部依赖"
        RL[raylib<br/>窗口/图形/音频/输入]
    end

    MAIN --> GA
    GA --> GS
    GS --> B
    GS --> P
    GS --> BR
    GS --> FW
    FW --> PT
    GA --> AM
    GA --> FM
    AM --> RL
    FM --> RL
    B --> RL
    P --> RL
    BR --> RL
    PT --> RL
```

### 1.2 模块依赖关系

```mermaid
graph LR
    subgraph "静态库依赖链"
        MAIN[main.exe] --> CORE[game_core]
        CORE --> ENT[game_entities]
        CORE --> EFF[game_effects]
        CORE --> RES[game_resources]
        EFF --> RL[raylib]
        RES --> RL
        ENT -.->|无外部依赖| NONE[ ]
    end
```

### 1.3 各模块代码量分布

```mermaid
pie title 代码量分布 (按模块)
    "core (Game.cpp)" : 592
    "resources (Audio+Font)" : 140
    "entities (Ball+Paddle+Brick)" : 15
    "effects (Particle)" : 5
    "main.cpp" : 6
```

---

## 二、核心抽象类型详解

### 2.1 实体层 — 纯数据 POD 结构体

所有实体都是 **Plain Old Data (POD)** 结构体，不包含任何方法逻辑，仅作为数据容器。

#### Ball（球）

```mermaid
classDiagram
    class Ball {
        +float x
        +float y
        +float vx
        +float vy
        +float radius
        +int lastTouchedPlayer
    }
    note for Ball "纯运动学对象\n位置+速度由GameApp每帧更新\nlastTouchedPlayer用于计分归属"
```

**设计意图**：Ball 是一个纯运动学对象。位置和速度由 GameApp 每帧更新，`lastTouchedPlayer` 用于计分归属判定。

#### Paddle（挡板）

```mermaid
classDiagram
    class Paddle {
        +float x
        +float y
    }
    note for Paddle "极简设计\n宽度/高度/颜色等渲染常量\n在Game.cpp中定义为constexpr"
```

**设计意图**：极简结构。挡板只有位置属性，宽度/高度/颜色等渲染常量在 Game.cpp 中定义为 `constexpr`，不存储在实体中。

#### Brick（砖块）

```mermaid
classDiagram
    class Brick {
        +float x
        +float y
        +BrickType type
        +int health
        +bool alive
        +float minX
        +float maxX
        +int direction
        +float speed
        +float time
    }

    class BrickType {
        <<enumeration>>
        Normal
        Split
        Tough
        Moving
        Accelerating
    }

    Brick --> BrickType
```

**BrickType 各类型行为对比**：

```mermaid
graph LR
    subgraph "砖块类型体系"
        N[Normal<br/>普通] -->|一击即碎| N1["+1分"]
        S[Split<br/>变向] -->|击碎后球随机变向| S1["+5分"]
        T[Tough<br/>三击] -->|3血→2血→1血→碎| T1["+1分"]
        M[Moving<br/>匀速] -->|左右匀速移动| M1["+2分"]
        A[Accelerating<br/>变速] -->|正弦变速移动| A1["+3分"]
    end
```

**设计意图**：Brick 通过 `type` 字段实现"类型化数据"，不同类型的砖块行为差异由 Game.cpp 中的逻辑函数处理（策略模式的一种简化替代）。移动类砖块（Moving/Accelerating）复用 `minX/maxX/direction/speed/time` 字段。

---

### 2.2 特效层 — 粒子系统

```mermaid
classDiagram
    class Particle {
        +Vector2 position
        +Vector2 velocity
        +float age
        +float lifetime
        +Color color
    }

    class Fireworks {
        +vector~Particle~ particles
        +float spawnTimer
    }

    Fireworks "1" --> "*" Particle : 包含
```

**粒子生命周期**：

```mermaid
stateDiagram-v2
    [*] --> 生成: spawnTimer归零触发
    生成 --> 运动: 赋予随机速度/角度
    运动 --> 渐隐: age接近lifetime
    渐隐 --> 移除: age >= lifetime
    移除 --> [*]
    
    state 运动 {
        [*] --> 水平移动: velocity.x
        [*] --> 垂直抛射: velocity.y + 重力
    }
```

**设计意图**：Fireworks 是一个简单的粒子发射器系统。每帧更新粒子位置、施加重力、根据 age/lifetime 计算透明度实现渐隐效果，超龄粒子被移除。`spawnTimer` 倒计时触发新一轮粒子爆发。

---

### 2.3 资源管理层 — RAII 风格管理器

#### AudioManager（音效管理器）

```mermaid
classDiagram
    class SafeSound {
        -Sound sound
        -bool loaded
    }

    class AudioManager {
        -SafeSound paddleHit_
        -SafeSound brickHit_
        -SafeSound ballLost_
        -SafeSound win_
        +load()
        +unload()
        +playPaddleHit()
        +playBrickHit()
        +playBallLost()
        +playWin()
    }

    AudioManager --> SafeSound : 包装
```

**SafeSound 安全机制**：

```mermaid
flowchart LR
    subgraph "加载流程"
        A[loadSoundSafe] --> B{文件存在<br/>且音频设备就绪?}
        B -->|是| C[LoadSound + loaded=true]
        B -->|否| D[loaded=false 空对象]
    end

    subgraph "播放流程"
        E[playSoundSafe] --> F{loaded?}
        F -->|是| G[PlaySound]
        F -->|否| H[静默跳过]
    end
```

**设计意图**：`SafeSound` 是一个"安全包装"模式，通过 `loaded` 标记避免在音效文件缺失时调用未初始化的 raylib 资源。所有音效操作都经过安全检查。

#### FontManager（字体管理器）

```mermaid
classDiagram
    class FontManager {
        -Font font_
        -vector~int~ codepoints_
        +load() bool
        +unload()
        +get() Font
        -decodeUtf8Codepoints() vector~int~
        -buildFontCodepoints() vector~int~
    }
```

**字体加载流程**：

```mermaid
flowchart TD
    A[load] --> B[检查字体文件是否存在]
    B -->|不存在| C[返回 false]
    B -->|存在| D[buildFontCodepoints]
    D --> E[收集 ASCII 32-126]
    E --> F[收集 UI 中文字符]
    F --> G[std::set 去重]
    G --> H[LoadFontEx 加载字体]
    H --> I{加载成功?}
    I -->|是| J[SetTextureFilter 双线性过滤]
    I -->|否| K[返回 false]
    J --> L[返回 true]
```

**设计意图**：负责加载中文字体文件，预计算所有游戏用到的字符的 Unicode 码点，确保 raylib 正确渲染中文。`buildFontCodepoints()` 通过 `std::set` 去重，包含 ASCII 可打印字符 + 游戏 UI 中文字符。

---

### 2.4 核心控制层 — 游戏状态机

#### GameState（游戏状态快照）

```mermaid
classDiagram
    class GameState {
        +Screen screen
        +bool won
        +int lostByPlayer
        +bool penaltyApplied
        +int p1Score
        +int p2Score
        +Difficulty difficulty
        +Paddle p1
        +Paddle p2
        +Ball ball
        +vector~Brick~ bricks
        +Fireworks fireworks
    }

    class GameApp {
        -GameState game_
        -FontManager fontManager_
        -AudioManager audioManager_
        +run() int
        -resetScores()
        -resetGame()
        -updateScreen(float dt)
        -updatePlaying(float dt)
        -drawScreen()
    }

    GameApp "1" --> "1" GameState : 持有
    GameApp "1" --> "1" FontManager : 持有
    GameApp "1" --> "1" AudioManager : 持有
```

**设计意图**：GameState 是整个游戏的"单一数据源"（Single Source of Truth），所有游戏逻辑都围绕这个结构体展开。

#### Screen（屏幕状态枚举）

```mermaid
stateDiagram-v2
    [*] --> Menu
    Menu --> Guide: 按 1/2/3/Enter 选难度
    Guide --> BrickGuide: 按 Space
    Guide --> Menu: 按 B / 点击返回
    BrickGuide --> Game: 按 Space
    BrickGuide --> Guide: 按 B / 点击返回
    Game --> Menu: 按 ESC
    Game --> Result: 砖块全消 / 球出界
    Result --> Menu: 按 R
    Result --> [*]: 按 ESC 退出
```

#### Difficulty（难度枚举）

```mermaid
graph LR
    subgraph "难度对球速的影响"
        E[Easy] -->|"×0.72"| S1["初始速度 (300, -170)"]
        N[Normal] -->|"×1.00"| S2["初始速度 (300, -170)"]
        H[Hard] -->|"×1.32"| S3["初始速度 (396, -224)"]
    end
```

---

## 三、游戏主循环与状态机

### 3.1 主循环流程

```mermaid
flowchart TD
    A["GameApp::run()"] --> B[InitWindow 初始化窗口]
    B --> C[InitAudioDevice]
    C --> D{fontManager.load<br/>加载字体?}
    D -->|失败| E[关闭资源 返回1]
    D -->|成功| F[audioManager.load 加载音效]
    F --> G[resetGame 重置游戏]
    G --> H[SetTargetFPS 60]
    H --> I{WindowShouldClose?}
    I -->|否| J[GetFrameTime 获取帧时间]
    J --> K[updateScreen dt]
    K --> L{WindowShouldClose?}
    L -->|否| M[drawScreen]
    M --> I
    L -->|是| N[audioManager.unload]
    I -->|是| N
    N --> O[fontManager.unload]
    O --> P[CloseAudioDevice]
    P --> Q[CloseWindow]
    Q --> R[返回0]
```

### 3.2 updateScreen 状态分发

```mermaid
flowchart TD
    A[updateScreen dt] --> B{screen 状态?}
    
    B -->|Menu| C[处理难度选择按键]
    C --> C1[1→Easy→Guide]
    C --> C2[2/Enter→Normal→Guide]
    C --> C3[3→Hard→Guide]
    C --> C4[Q→CloseWindow]
    
    B -->|Guide| D[处理指引界面按键]
    D --> D1[B→Menu]
    D --> D2[Space→BrickGuide]
    
    B -->|BrickGuide| E[处理砖块说明按键]
    E --> E1[B→Guide]
    E --> E2[Space→resetGame→Game]
    
    B -->|Game| F[处理游戏按键]
    F --> F1[ESC→Menu]
    F --> F2[updatePlaying dt]
    
    B -->|Result| G[处理结算按键]
    G --> G1[won→updateFireworks]
    G --> G2[R→Menu]
    G --> G3[ESC→CloseWindow]
```

---

## 四、游戏物理与碰撞系统

### 4.1 每帧更新流程

```mermaid
flowchart TD
    A["updatePlaying(dt)"] --> B[挡板输入处理]
    B --> B1["←/→ 移动 P1"]
    B --> B2["A/D 移动 P2"]
    B1 --> C[clamp 挡板边界]
    B2 --> C
    
    C --> D[updateMovingBricks 更新移动砖块]
    D --> E[球位置更新 x+=vx*dt, y+=vy*dt]
    
    E --> F{球碰左右墙?}
    F -->|是| G[反弹 vx = -vx]
    F -->|否| H
    
    G --> H{球碰 P1 挡板?}
    H -->|是| I[bounceFromPaddle 反弹]
    H -->|否| J
    
    I --> J{球碰 P2 挡板?}
    J -->|是| K[bounceFromPaddle 反弹]
    J -->|否| L
    
    K --> L{球碰砖块?}
    L -->|是| M[hitBrick 处理砖块碰撞]
    L -->|否| N
    
    M --> N{砖块全消?}
    N -->|是| O[won=true → Result]
    N -->|否| P
    
    O --> Q[播放胜利音效]
    P --> R{球出界?}
    R -->|是| S[applyDropPenalty 扣分 → Result]
    R -->|否| T[结束]
```

### 4.2 挡板反弹算法

```mermaid
flowchart TD
    A["bounceFromPaddle(ball, paddle, direction, player)"] --> B["计算偏移比例"]
    B --> C["offset = (ball.x - paddle中心) / (挡板半宽)"]
    C --> D["clamp offset 到 [-1.0, 1.0]"]
    D --> E["speed = sqrt(vx² + vy²) + 10"]
    E --> F["新速度:"]
    F --> G["vx = offset × speed × 0.8"]
    F --> H["vy = direction × max(150, speed × 0.72)"]
    G --> I["更新 ball.lastTouchedPlayer = player"]
    H --> I
```

```mermaid
graph LR
    subgraph "反弹角度示意"
        direction LR
        L["← 撞左边缘<br/>大角度向左"] --> C["撞中间<br/>垂直向上"]
        C --> R["撞右边缘<br/>大角度向右"]
    end
```

**设计要点**：反弹角度取决于球撞击挡板的位置（中间→垂直反弹，边缘→大角度反弹），每次碰撞球速增加 10，形成渐进难度。

### 4.3 砖块碰撞处理

```mermaid
flowchart TD
    A["hitBrick(game, brick, audio)"] --> B[播放砖块碰撞音效]
    B --> C{brick.type?}
    
    C -->|Split 变向| D[砖块消失]
    D --> D1[加5分]
    D1 --> D2[setSplitDirection 球随机变向]
    
    C -->|Moving 匀速| E[砖块消失]
    E --> E1[加2分]
    
    C -->|Accelerating 变速| F[砖块消失]
    F --> F1[加3分]
    
    C -->|Tough 三击| G[health -= 1]
    G --> G1{health ≤ 0?}
    G1 -->|是| G2[砖块消失 加1分]
    G1 -->|否| G3[砖块保留 颜色变化]
    
    C -->|Normal 普通| H[砖块消失]
    H --> H1[加1分]
```

### 4.4 移动砖块运动算法

```mermaid
flowchart TD
    A["updateMovingBricks(game, dt)"] --> B[遍历所有砖块]
    B --> C{alive 且 类型为 Moving/Accelerating?}
    C -->|否| D[跳过]
    C -->|是| E[time += dt]
    
    E --> F{Accelerating?}
    F -->|是| G["currentSpeed = speed × (0.55 + 0.9 × sin(time×3))"]
    F -->|否| H["currentSpeed = speed (匀速)"]
    
    G --> I["x += direction × currentSpeed × dt"]
    H --> I
    
    I --> J{x ≤ minX?}
    J -->|是| K[x = minX, direction = 1]
    J -->|否| L
    
    L --> M{x ≥ maxX?}
    M -->|是| N[x = maxX, direction = -1]
    M -->|否| O[继续]
```

---

## 五、数据流与依赖关系

### 5.1 数据流方向

```mermaid
flowchart LR
    subgraph "输入"
        KB[键盘输入]
    end
    
    subgraph "更新"
        UP[updatePlaying]
        US[updateScreen]
    end
    
    subgraph "状态"
        GS[GameState]
    end
    
    subgraph "输出"
        DR[drawScreen]
    end
    
    KB -->|按键事件| UP
    KB -->|按键事件| US
    UP -->|修改| GS
    US -->|修改| GS
    GS -->|读取| DR
```

### 5.2 计分数据流

```mermaid
flowchart TD
    A[球碰挡板] --> B[ball.lastTouchedPlayer = 玩家编号]
    B --> C[球碰砖块]
    C --> D{lastTouchedPlayer?}
    D -->|1| E[p1Score += 砖块分值]
    D -->|2| F[p2Score += 砖块分值]
    
    G[球出界] --> H[applyDropPenalty]
    H --> I{lastTouchedPlayer?}
    I -->|1| J[p1Score -= 10]
    I -->|2| K[p2Score -= 10]
    I -->|0| L[不扣分]
```

---

## 六、关键设计模式与抽象

### 6.1 使用的设计模式

```mermaid
graph TD
    subgraph "设计模式应用"
        SM[状态模式] -->|Screen枚举+updateScreen| SM1[屏幕状态机<br/>Menu→Guide→BrickGuide→Game→Result]
        SS[单一数据源] -->|GameState结构体| SS1[所有游戏状态集中管理]
        SW[安全包装] -->|SafeSound| SW1[包装raylib Sound<br/>防止未加载时调用]
        FM[工厂方法] -->|makeBrick/initialBall| FM1[根据参数创建实体实例]
        ST[策略模式简化] -->|BrickType枚举+hitBrick| ST1[通过类型分支处理不同砖块行为]
    end
```

### 6.2 未使用的模式（有意简化）

```mermaid
graph LR
    subgraph "有意避免的复杂度"
        A[❌ 继承/多态] -->|所有实体都是struct<br/>没有虚函数| A1
        B[❌ ECS实体组件系统] -->|直接操作数据结构| B1
        C[❌ 事件系统] -->|碰撞处理直接调用函数| C1
        D[❌ 资源缓存池] -->|音效/字体在游戏生命周期内常驻| D1
    end
```

### 6.3 抽象层次总结

```mermaid
graph BT
    subgraph "第4层: 游戏逻辑"
        L4_1[GameApp 主循环+状态机+物理+碰撞+计分]
        L4_2[GameState 全局状态容器]
        L4_3[Fireworks 粒子系统逻辑]
    end
    
    subgraph "第3层: 数据实体"
        L3_1[Ball 位置/速度数据]
        L3_2[Paddle 位置数据]
        L3_3[Brick 位置+类型+状态数据]
        L3_4[Particle 粒子运动数据]
    end
    
    subgraph "第2层: 资源管理"
        L2_1[AudioManager 音效加载/播放/卸载]
        L2_2[FontManager 字体加载/码点管理]
    end
    
    subgraph "第1层: 外部依赖"
        L1[raylib 窗口/图形/音频/输入]
    end
    
    L4_1 --> L4_2
    L4_1 --> L4_3
    L4_2 --> L3_1
    L4_2 --> L3_2
    L4_2 --> L3_3
    L4_3 --> L3_4
    L4_1 --> L2_1
    L4_1 --> L2_2
    L2_1 --> L1
    L2_2 --> L1
    L3_1 --> L1
    L3_2 --> L1
    L3_3 --> L1
    L3_4 --> L1
```

---

## 七、编译系统结构

```mermaid
graph TD
    subgraph "构建系统"
        ROOT[CMakeLists.txt 根]
        ROOT --> SRC[src/CMakeLists.txt]
        
        SRC --> ENT[src/entities/CMakeLists.txt]
        SRC --> EFF[src/effects/CMakeLists.txt]
        SRC --> RES[src/resources/CMakeLists.txt]
        SRC --> CORE[src/core/CMakeLists.txt]
        SRC --> MAIN[main.cpp]
        
        ENT -->|静态库| ENT_LIB[game_entities]
        EFF -->|静态库| EFF_LIB[game_effects]
        RES -->|静态库| RES_LIB[game_resources]
        CORE -->|静态库| CORE_LIB[game_core]
        
        MAIN -->|链接| CORE_LIB
        MAIN -->|链接| ENT_LIB
        MAIN -->|链接| EFF_LIB
        MAIN -->|链接| RES_LIB
        MAIN -->|链接| RL[raylib]
        
        CORE_LIB -->|链接| ENT_LIB
        CORE_LIB -->|链接| EFF_LIB
        CORE_LIB -->|链接| RES_LIB
        CORE_LIB -->|链接| RL
        
        EFF_LIB -->|链接| RL
        RES_LIB -->|链接| RL
    end
```

构建命令：
```bash
cmake -S . -B build
cmake --build build
./build/src/brick
```

---

## 八、常量与配置

```mermaid
graph TD
    subgraph "窗口配置"
        W1[窗口: 960×640]
        W2[游戏区域: 864×468]
        W3[游戏区域偏移: (48, 92)]
    end
    
    subgraph "实体尺寸"
        E1[挡板: 150×14]
        E2[砖块: 52×22]
        E3[球半径: 8]
    end
    
    subgraph "布局配置"
        L1[砖块: 4行×12列]
        L2[砖块间距: 14px]
        L3[挡板速度: 460px/s]
    end
    
    subgraph "难度系数"
        D1[Easy: 球速×0.72]
        D2[Normal: 球速×1.00]
        D3[Hard: 球速×1.32]
    end
```

---

## 九、项目文件清单

```mermaid
graph TD
    ROOT[项目根目录] --> CMAKE[CMakeLists.txt]
    ROOT --> README[README.md]
    ROOT --> ASSETS[assets/]
    ROOT --> DOCS[docs/]
    ROOT --> SRC[src/]
    
    ASSETS --> FONTS[fonts/]
    ASSETS --> SOUNDS[sounds/]
    FONTS --> FONT[NotoSansCJKsc-Regular.ttf]
    SOUNDS --> S1[ball_lost.wav]
    SOUNDS --> S2[brick_hit.wav]
    SOUNDS --> S3[paddle_hit.wav]
    SOUNDS --> S4[win.wav]
    
    DOCS --> ARCH[architecture.md]
    
    SRC --> SRC_CMAKE[CMakeLists.txt]
    SRC --> MAIN[main.cpp]
    SRC --> CORE[core/]
    SRC --> ENT[entities/]
    SRC --> EFF[effects/]
    SRC --> RES[resources/]
    
    CORE --> CORE_H[Game.h]
    CORE --> CORE_CPP[Game.cpp]
    CORE --> CORE_CMAKE[CMakeLists.txt]
    
    ENT --> ENT_H1[Ball.h / .cpp]
    ENT --> ENT_H2[Paddle.h / .cpp]
    ENT --> ENT_H3[Brick.h / .cpp]
    ENT --> ENT_CMAKE[CMakeLists.txt]
    
    EFF --> EFF_H[Particle.h / .cpp]
    EFF --> EFF_CMAKE[CMakeLists.txt]
    
    RES --> RES_H1[AudioManager.h / .cpp]
    RES --> RES_H2[FontManager.h / .cpp]
    RES --> RES_CMAKE[CMakeLists.txt]
```
