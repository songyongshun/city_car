# 摄像头坐标系统分析文档

本文档基于 `icar_autopilot_2026th` 项目代码，详细分析小车摄像头的各类坐标系、坐标变换关系及参数定义。

---

## 1. 硬件与采集参数

### 1.1 摄像头设备

| 项目 | 值 | 说明 |
|------|-----|------|
| 设备路径 | `/dev/video0` | V4L2 接口 |
| 默认分辨率 | 320 × 240 | `COLSCAMERA × ROWSCAMERA` |
| 备用分辨率 | 640 × 480 | `camera.cpp` 中先采集后 resize 至 320×240 |
| 帧率 | 30 FPS | `CAP_PROP_FPS` |

### 1.2 分辨率常量 (`include/utils/tools.hpp`)

```cpp
#define COLSCAMERA 320   // 相机的列数 (宽)
#define ROWSCAMERA 240   // 相机的行数 (高)
#define COLSIMAGE 320    // 图像的列数
#define ROWSIMAGE 240    // 图像的行数
#define COLSIMAGEIPM 800 // IPM 图像的列数
#define ROWSIMAGEIPM 500 // IPM 图像的行数
```


## 2. 图像坐标系 (Image Coordinate System)

### 2.1 原始图像域 (Original Domain)

摄像头采集的原始图像采用 OpenCV 标准像素坐标系：

- **原点 (0, 0)**：图像左上角
- **x 轴**：水平方向，向右为正，范围 `[0, COLSCAMERA-1]` = `[0, 319]`
- **y 轴**：垂直方向，向下为正，范围 `[0, ROWSCAMERA-1]` = `[0, 239]`
- **单位**：像素 (pixel)

四个角点对应（来自 `include/ctrl/mapping.hpp`）：

| 角点 | 坐标 (x, y) | 说明 |
|------|-------------|------|
| 左上 | (0, 0) | `m_origPoints[0]` |
| 左下 | (0, 239) | `m_origPoints[1]` |
| 右下 | (319, 239) | `m_origPoints[2]` |
| 右上 | (319, 0) | `m_origPoints[3]` |

> **注意**：OpenCV 的图像坐标系中，y 轴向下为正，这与数学中 Cartesian 坐标系 y 轴向上为正相反。

### 2.2 图像矩阵存储

OpenCV `cv::Mat` 按行优先存储：
- `img.at<Vec3b>(y, x)` 访问第 `y` 行第 `x` 列的像素
- `img.cols` = 列数 (width) = x 范围
- `img.rows` = 行数 (height) = y 范围


## 3. 摄像机内参与畸变 (Camera Intrinsics)

### 3.1 内参矩阵 (Camera Matrix)

3×3 单精度浮点矩阵，存储在 `../res/calibration/valid/calibration.xml` 中的 `cameraMatrix` 节点：

```
cameraMatrix = [ fx  0  cx ]
               [  0 fy  cy ]
               [  0  0   1 ]
```

- `fx`, `fy`：焦距（像素单位）
- `cx`, `cy`：主点坐标（光学中心在图像中的像素位置）

### 3.2 畸变系数 (Distortion Coefficients)

1×5 单精度浮点向量，存储在 `distCoeffs` 节点：

```
distCoeffs = [ k1  k2  p1  p2  k3 ]
```

- `k1, k2, k3`：径向畸变系数
- `p1, p2`：切向畸变系数

### 3.3 加载流程

在 `Predeal::Predeal(int bin)` (`src/ctrl/predeal.cpp`) 中：

```cpp
cameraMatrix = cv::Mat(3, 3, CV_32FC1, Scalar::all(0));
distCoeffs   = cv::Mat(1, 5, CV_32FC1, Scalar::all(0));
FileStorage file;
file.open("../res/calibration/valid/calibration.xml", FileStorage::READ);
file["cameraMatrix"] >> cameraMatrix;
file["distCoeffs"] >> distCoeffs;
```

### 3.4 图像去畸变 (Undistortion)

使用 `cv::initUndistortRectifyMap` + `cv::remap` 进行去畸变，变换矩阵 `R` 为单位矩阵（无旋转校正）：

```cpp
cv::Mat rotMatrix = cv::Mat::eye(3, 3, CV_32F);
initUndistortRectifyMap(cameraMatrix, distCoeffs, rotMatrix, cameraMatrix,
                        sizeImage, CV_32FC1, mapx, mapy);
remap(img, img, mapx, mapy, INTER_LINEAR);
```

去畸变后，像素坐标仍在原始图像域 (320×240) 中，只是坐标值被重映射以消除镜头畸变。


## 4. 世界坐标系与标定 (World Coordinate System)

### 4.1 标定板参数 (`src/tool/calibration.cpp`)

```cpp
Size sizeBoard = Size(11, 8);   // 标定板角点数 (行, 列)
Size sizeSquare = Size(20, 20); // 每个棋盘格边长，单位 mm
```

### 4.2 世界坐标系定义

标定时假设标定板放置于世界坐标系的 `z=0` 平面上：

```cpp
Point3f realPoint;
realPoint.x = i * sizeSquare.width;  // i: 行索引, 单位 mm
realPoint.y = j * sizeSquare.height; // j: 列索引, 单位 mm
realPoint.z = 0;                     // 平面内，z 恒为 0
```

- **原点 (0, 0, 0)**：标定板左上角第一个角点
- **x 轴**：沿标定板行方向（垂直于图像采集方向的某一轴），单位 mm
- **y 轴**：沿标定板列方向，单位 mm
- **z 轴**：垂直于标定板平面，单位 mm

### 4.3 标定输出

标定过程求解：
- **内参矩阵** `cameraMatrix` (3×3)
- **畸变系数** `distCoeffs` (1×5)
- **旋转向量** `rvecs`：世界坐标系 → 相机坐标系的旋转
- **平移向量** `tvecs`：世界坐标系 → 相机坐标系的平移

结果保存至 `../res/calibration/calibration.xml`，评价报告保存至 `../res/calibration/assessment.txt`，验证集参数保存至 `../res/calibration/valid/calibration.xml`。


## 5. 逆透视变换 / 鸟瞰图 (IPM - Inverse Perspective Mapping)

### 5.1 变换概述

IPM 将原始透视图像变换为俯视（鸟瞰）视图，便于赛道线提取和距离估算。全局实例 `ipm` 定义于 `include/utils/tools.hpp`：

```cpp
inline Mapping ipm = Mapping(Size(COLSIMAGE, ROWSIMAGE),
                             Size(COLSIMAGEIPM, ROWSIMAGEIPM));
```

即：`320×240` 原始域 → `800×500` 矫正域。

### 5.2 对应点对 (`include/ctrl/mapping.hpp`)

**原始域 (src, 320×240)** → **矫正域 (dst, 800×500)**

| 角点 | 原始域 (x, y) | 矫正域 (x, y) | 说明 |
|------|---------------|---------------|------|
| 左上 | (0, 0) | (10, 10) |  |
| 左下 | (0, 239) | (330, 490) |  |
| 右下 | (319, 239) | (470, 490) |  |
| 右上 | (319, 0) | (790, 10) |  |

变换矩阵计算：

```cpp
m_H = getPerspectiveTransform(m_origPoints, m_dstPoints);  // 3×3 单应性矩阵
m_H_inv = m_H.inv();                                       // 逆变换矩阵
```

### 5.3 坐标变换 API

在 `Mapping` 类中 (`include/ctrl/mapping.hpp`):

| 方法 | 输入 | 输出 | 说明 |
|------|------|------|------|
| `homography(const Point2d&)` | 原始域坐标 | 矫正域坐标 | 正向变换 (原图 → IPM) |
| `homographyInv(const Point2d&)` | 矫正域坐标 | 原始域坐标 | 逆向变换 (IPM → 原图) |
| `homography(const Mat&, Mat&)` | 原始域图像 | 矫正域图像 | 图像级正向变换 |
| `homographyInv(const Mat&, Mat&)` | 矫正域图像 | 原始域图像 | 图像级逆向变换 |

### 5.4 坐标分量互换习惯

代码中多处出现将 `(row, col)` 或 `(y, x)` 互换作为 `Point2d` 输入的习惯：

```cpp
// tools.hpp breakpointCheck 中：
Point2f a, b;
a.x = startPoint.y;  // 将行号作为 x
a.y = startPoint.x;  // 将列号作为 y
Point2f c = ipm.homography(a);
```

这意味着在调用 `ipm.homography` 时，代码习惯上将图像的 `(y, x)` 映射为 OpenCV Point 的 `(x, y)`，即：
- Point.x = 图像行号 (y 坐标)
- Point.y = 图像列号 (x 坐标)

> ⚠️ **注意**：这是一种代码层面的约定，并非标准数学坐标系变换。在阅读或修改代码时需特别留意坐标分量是否已互换。


## 6. 图像预处理流程与坐标变换链

### 6.1 完整流程 (`icar.cpp` / `running.cpp`)

```
摄像头采集 (320×240)
    ↓
图像去畸变 (correction)          → 仍在原始图像域，消除镜头畸变
    ↓
图像二值化 (binaryzation)        → 灰度 + 阈值分割
    ↓
赛道识别 (track->handle)         → 在二值图像上提取赛道边界点
    ↓
IPM 透视变换 (ipm.homography)    → 可选，生成鸟瞰图 (800×500)
    ↓
FSM 状态机决策 + 控制中心计算    → 基于图像特征计算舵机/速度
```

### 6.2 图像裁剪 (`Predeal::imgCutting`)

```cpp
cv::Rect roi(40, 55, 260, 120); // (x, y, width, height)
img = img(roi);                 // 抠图：左上角 (40, 55)，大小 260×120
cv::resize(img, img, cv::Size(300, 180), 0, 0, cv::INTER_NEAREST);
```

裁剪后的坐标系：
- 新原点：原图像的 (40, 55)
- 新范围：x ∈ [40, 299], y ∈ [55, 174]
- 经过 resize 后映射到 300×180，坐标需按比例缩放

> **注意**：`imgCutting` 在当前主流程中被注释掉了（`// predeal->imgCutting(img);`），仅在 `imging.cpp` 中作为可选步骤存在。

## 7. AI 检测结果坐标 (`PredictResult`)

### 7.1 结构定义 (`include/utils/tools.hpp`)

```cpp
struct PredictResult
{
    int type;          // ID (AI 标签)
    std::string label; // 标签名称
    float score;       // 置信度
    int x;             // 坐标 (左上角点) - 列号
    int y;             // 坐标 (左上角点) - 行号
    int width;         // 宽度 (列方向)
    int height;        // 高度 (行方向)
};
```

- 坐标系：原始图像坐标系 (320×240)
- `(x, y)` 为 bounding box 左上角
- `x` 为列方向 (水平)，`y` 为行方向 (垂直)
- 右下角坐标为 `(x + width, y + height)`

### 7.2 AI 标签枚举

| ID | 标签 | 中文 |
|----|------|------|
| 0 | LABEL_CONE | 锥桶 |
| 1 | LABEL_PERSON | 行人 |
| 2 | LABEL_BUSY | 施工区标志 |
| 3 | LABEL_LIMIT | 限速标志 |
| 4 | LABEL_UNLIMIT | 解除限速标志 |
| 5 | LABEL_PARK | 停车场 |
| 6 | LABEL_GATE | ETC 阻拦杆 |
| 7 | LABEL_CROSS | 斑马线 |
| 8 | LABEL_FORK | 岔路标志 |
| 9 | LABEL_LEFT | 左转标志 |
| 10 | LABEL_CHOICE | 卜型箭头标志 |
| 11 | LABEL_STATION | 停靠点标志 |


## 8. 坐标系关系总览

```
世界坐标系 (mm, z=0 平面)
      ↓ [外参: R, t + 内参]
相机坐标系 (mm)
      ↓ [投影: cameraMatrix + 畸变]
原始图像坐标系 (像素, 320×240, 原点左上角)
      ↓ [去畸变: remap]
原始图像坐标系 (去畸变后，仍 320×240)
      ↓ [IPM: getPerspectiveTransform]
IPM 鸟瞰图坐标系 (像素, 800×500)
```

### 坐标变换公式

1. **世界 → 图像** (相机投影模型)：
   ```
   s · [u, v, 1]^T = cameraMatrix · [R | t] · [X, Y, Z, 1]^T
   ```
   其中 `s` 为尺度因子，`(u, v)` 为图像像素坐标。

2. **图像 → IPM** (单应性变换)：
   ```
   [u_ipm, v_ipm, w]^T = H · [u_orig, v_orig, 1]^T
   u_ipm' = u_ipm / w,  v_ipm' = v_ipm / w
   ```

3. **IPM → 图像** (逆单应性变换)：
   ```
   [u_orig, v_orig, w]^T = H_inv · [u_ipm, v_ipm, 1]^T
   ```

## 9. 关键文件索引

| 文件 | 路径 | 职责 |
|------|------|------|
| 工具常量 | `include/utils/tools.hpp` | 分辨率常量、AI 标签、PredictResult、全局 `ipm` 实例 |
| 映射变换 | `include/ctrl/mapping.hpp` | IPM 单变换矩阵、homography/homographyInv 实现 |
| 预处理 | `include/ctrl/predeal.hpp` + `src/ctrl/predeal.cpp` | 去畸变、二值化、裁剪、内参加载 |
| 标定工具 | `src/tool/calibration.cpp` | 棋盘格标定、内外参求解、世界坐标系定义 |
| 摄像头测试 | `src/tool/camera.cpp` | 相机参数打印、田字格基准线 |
| 检测工具 | `src/tool/detection.cpp` | AI 推理、去畸变、 bounding box 输出 |
| 主控流程 | `src/icar.cpp` + `src/tool/running.cpp` | 采集 → 预处理 → 赛道识别 → FSM → 控制 |

## 10. 注意事项

1. **y 轴方向**：OpenCV 图像坐标系 y 轴向下为正，与常用的 Cartesian 坐标系（y 向上）相反。进行物理距离或角度计算时需注意符号。

2. **坐标分量互换**：代码中多处将 `(row, col)` 互换后作为 `Point2d` 的 `(x, y)` 传入 `ipm.homography`，属于代码约定而非标准变换，需按实际使用场景核对。

3. **去畸变依赖**：若 `../res/calibration/valid/calibration.xml` 不存在，`Predeal` 会初始化失败 (`enable = false`)，图像将不进行去畸变处理。

4. **IPM 仅为透视变换**：IPM 基于单应性矩阵，假设场景为平面（地面），不适用于高度变化显著的三维目标（如立杆、锥桶顶部）。

5. **分辨率不一致**：`camera.cpp` 中使用 640×480 采集后 resize 至 320×240，而其他模块直接采集 320×240。两者在后续处理中视为相同坐标系，但采集阶段的缩放可能引入轻微插值误差。

---

*文档生成自 `icar_autopilot_2026th` 项目源码分析 (commit: c533fe9)*
