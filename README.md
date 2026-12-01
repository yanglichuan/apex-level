# ApexLevel — 极速精密 Android 水平仪

ApexLevel 是一款专为**极致性能、零延迟响应与高刷流畅度（最高 120–144 FPS）**打造的原生 Android 精密水平仪，基于 **C++20 NDK 传感器融合引擎** 与 **OpenGL ES 3.0 单 Pass 着色器渲染** 构建，Release APK 仅 **1.1 MB**。

## 实机性能指标（实测数据）

| 指标 | 实测表现（vivo V2507A / Android 15） |
| --- | --- |
| **冷启动耗时** | **461 ms**（零第三方重框架开销） |
| **GPU 单帧耗时** | **P50: 2 ms / P99: 3 ms**（352 帧内 0 帧 ≥ 5 ms） |
| **总帧渲染耗时** | **P50–P95: 5 ms**（稳定跑满高刷显示通道） |
| **IMU 采样频率** | **200 Hz – 400 Hz**（原生 `ASensorManager` + `ALooper` 独立高优线程） |
| **APK 体积** | **1.1 MB**（含 `arm64-v8a` / `armeabi-v7a` / `x86_64` 与 R8 压缩） |

## 界面展示

| 平面牛眼 · 零度锁定 | 平面牛眼 · 动态矢量追踪 | 靠尺倾角 · 45° 精确对齐 | 精密波形 · 双轴示波器 |
| :---: | :---: | :---: | :---: |
| ![平面牛眼零度锁定](docs/screenshots/01_bullseye_level.png) | ![平面牛眼动态倾斜](docs/screenshots/02_bullseye_tilted.png) | ![靠尺倾角45度对齐](docs/screenshots/03_edge_45deg.png) | ![精密波形示波器](docs/screenshots/04_waveform_scope.png) |

## 核心架构亮点

- **原生 C++ 高频传感器融合 (`NativeSensorLoop` + `SensorFusion`)**
  - 通过 NDK `ASensorManager` + `ALooper` 在独立高优先级线程中采集加速度计与陀螺仪，支持 400 Hz 以内硬件极速采样与陀螺仪积分累加。
  - **自适应互补重力观测器**：转动时利用陀螺仪实现亚毫秒级零延迟跟随；静止时收紧加速度计锁相环并抑制外力敲击冲击，兼顾 `0.01°` 稳态精度与瞬态跟手性。
  - **锁自由三重缓冲 (`TripleBuffer<SensorSnapshot>`)**：传感器线程与 OpenGL 渲染线程之间零锁、零堆分配数据交换。
- **OpenGL ES 3.0 实时矢量着色器 (`GlRenderer`)**
  - 单 Pass 全屏抗锯齿 SDF 渲染 CNC 钛金属拉丝表盘、动态重力光效、弯月面折射气泡、壁面挤压形变及零度锁定电磁脉冲波。
  - 针对有效像素区域进行径向分支裁剪与预设常量上传，大幅降低 ALU 开销，高刷下依然保持极低功耗。
  - 自动查询设备 `Display.Mode` 并通过 `preferredDisplayModeId` 与 `Surface.setFrameRate` 锁定最高可用屏幕刷新率。
- **三种精密测量模式**
  1. **平面牛眼 (`BULLSEYE_2D`)**：360° 双轴 X/Y 倾角、`0.5° / 2° / 5° / 10°` 校准同心靶环、激光倾角矢量与高边方位信标。
  2. **靠尺倾角 (`EDGE_VIAL_1D`)**：自动识别平放与侧立靠尺姿态，提供 360° 随动地平线分度盘、管状玻璃水准泡、前倾微调条及 `0° / 45° / 90°` 自动吸附锁定。
  3. **精密波形 (`WAVEFORM_SCOPE`)**：实时 128 点双轴微倾角示波器 + 10x 超高精度微调靶盘（`±1.5°` 量程）+ RMS 微震抖动与峰值统计。
- **实用功能与交互**
  - **3D 罗德里格斯任意表面归零校准**：支持平面及侧边斜坡相对归零并持久化保存，一键恢复绝对重力基准。
  - **多单位切换**：支持 `°`（角度）、`%`（坡度）、`mm/m`、`in/ft` 实时换算。
  - **读数冻结 (`HOLD`) 与触觉反馈**：冻结波形与读数，提供零度/45° 锁定瞬间的触觉震动与合成低延迟提示音。

## 项目结构

```text
apex-level/
├── app/src/main/
│   ├── cpp/
│   │   ├── math_types.hpp           # Vec3 / Mat3 / SensorSample / Telemetry 基础类型
│   │   ├── sensor_fusion.hpp/.cpp   # 自适应 IMU 陀螺仪+加速度计重力融合算法
│   │   ├── tilt_solver.hpp/.cpp     # 3D 罗德里格斯校准、平/立态识别与迟滞锁定
│   │   ├── bubble_physics.hpp/.cpp  # 临界阻尼流体动力学与气泡形变/脉冲解算
│   │   ├── waveform_buffer.hpp      # 定长零分配环形波形与 RMS 抖动计算
│   │   ├── native_sensor_loop.*     # NDK ASensorManager + ALooper 高频采集线程
│   │   ├── gl_shader_sources.hpp    # OpenGL ES 3.0 全矢量表盘与示波器着色器
│   │   ├── gl_renderer.hpp/.cpp     # GLES3 渲染器与帧率/遥测汇总
│   │   └── jni_bridge.cpp           # 零分配 JNI 桥接层
│   └── kotlin/com/ko/apexlevel/
│       ├── domain/                  # InstrumentMode / TiltUnit / CalibrationStore / 单位换算
│       ├── display/                 # RefreshRateController 高刷锁定控制器
│       ├── feedback/                # TactileAudioFeedback 触觉震动与静态音频提示
│       ├── nativeengine/            # NativeBridge JNI 封装
│       └── ui/                      # MainActivity / LevelGlSurfaceView / HudOverlayController
├── app/src/test/                    # Kotlin JVM 单元测试（10 项测试）
├── cpp_tests/                       # C++ 原生引擎单元测试（7 组测试套件）
└── docs/screenshots/                # 实机界面截图
```

## 环境要求

- Android SDK Platform 35（`compileSdk = 35`, `minSdk = 26`, `targetSdk = 35`）
- Android NDK `26.3.11579264` & CMake `3.22.1`
- JDK 17 或 JDK 21

## 构建与测试

### 1. 运行 C++ 原生引擎单元测试
```bash
clang++ -std=c++20 -O2 -Wall -Wextra -Werror \
  cpp_tests/test_native_engine.cpp \
  app/src/main/cpp/sensor_fusion.cpp \
  app/src/main/cpp/tilt_solver.cpp \
  app/src/main/cpp/bubble_physics.cpp \
  -o /tmp/apex_native_tests && /tmp/apex_native_tests
```

### 2. 运行 Android JVM 单元测试并构建 APK
```bash
./gradlew testDebugUnitTest assembleDebug assembleRelease
```

### 3. 安装与启动
```bash
adb install -r app/build/outputs/apk/release/app-release.apk
adb shell am start -n com.ko.apexlevel/.ui.MainActivity
```
