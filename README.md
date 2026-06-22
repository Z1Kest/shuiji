# 输油管道水击分析与控制模拟

本项目用于《输油管道水击分析与控制》课程设计，基于特征线法（MOC）对含中间泵站的两段输油管道进行水击瞬态模拟。由 C++ 编写核心求解器，Python 生成交互式 HTML 图表。

## 运行环境

- **编译器**：g++（MinGW / MSYS2），支持 C++11
- **Python**：3.x（仅用于图表生成，需 tkinter 内置模块）
- **浏览器**：任意现代浏览器（Chrome/Edge/Firefox），用于查看 HTML 图表

Windows / Linux 均可编译运行，无需安装第三方 Python 包。

## 快速开始

```bash
# 1. 编译
g++ -std=c++11 -Wall -o waterhammer main.cpp solver/MOC_solver.cpp -lm

# 2. 运行模拟（生成 CSV 数据文件）
./waterhammer

# 3. 生成交互式图表（自动在浏览器打开）
python plot_waterhammer.py
```

运行后生成以下文件：

| 文件 | 说明 |
|---|---|
| `waterhammer_results.csv` | 关键节点逐时刻水头/流量数据 |
| `waterhammer_profile.csv` | 指定时刻全线沿程分布快照 |
| `waterhammer_charts.html` | 6 张 Chart.js 交互式曲线图 |

## 物理模型

### 管道系统

```
首站储罐(H=30m) → 首站泵(Hc1=550m) → 管道1(130km) → 中间泵站(Hc2=A2-B2·Q²) → 管道2(88km) → 末站阀门(0.4MPa背压)
```

- 柴油密度 ρ = 842.1 kg/m³
- 钢管外径 457mm，壁厚 7.1mm
- 水击波速 a₁ = 1083.33 m/s（管段1），a₂ = 1100.0 m/s（管段2）
- 网格步长 Δx₁ = 1083.33 m (N₁=120)，Δx₂ = 1100.0 m (N₂=80)，Δt = 1s

### 初始稳态求解

相比较给出的示例代码，本项目没有预设初始流量，而是通过能量平衡方程二分迭代反推真实稳态流量 Q₀：

```
H_tank + H_pump1 - f·L₁·Q₀¹·⁷⁵ + H_pump2(Q₀) - f·L₂·Q₀¹·⁷⁵ = H_out + Kv_open·Q₀²
```

这样做的好处是初始水头分布与边界条件自洽，消除了由人为指定流量导致的初始振荡，瞬态计算结果更可靠。

### 特征线法（MOC）

水击偏微分方程沿特征线 dx/dt = ±a 转化为常微分方程。离散后：

**C⁺ 特征线（i-1 → i）：**
```
H_p,i = R_qian - S_qian · Q_p,i
R_qian = H_i-1 + Cw · Q_i-1
S_qian = Cw + f · Δx · |Q_i-1|^0.75
```

**C⁻ 特征线（i+1 → i）：**
```
H_p,i = R_hou + S_hou · Q_p,i
R_hou = H_i+1 - Cw · Q_i+1
S_hou = Cw + f · Δx · |Q_i+1|^0.75
```

内节点联立 C⁺ 和 C⁻ 直接求解 Q 和 H；边界节点（首站、中间站、末站）分别与相应的特征线方程联立求解一元二次方程。

摩阻系数 f = 0.0607 由巴特涅夫公式（m=0.25, β=0.0246）结合管径计算得到，适用于水力过渡区（Re ≈ 4.8×10⁵）。

### 边界条件

- **首站**：储罐恒压 + 泵扬程 + 阀门阻力 → 与管段1 C⁻ 联立
- **中间站**：管段1 C⁺ + 管段2 C⁻ + 泵特性 H = A₂ - B₂·Q² 三联立
- **末站**：管段2 C⁺ + 时变阀门阻力 Kv(t) + 背压 0.4 MPa 联立
- **阀门关闭**：0~10s 线性关阀过程（Kv ∝ 1/面积²），10s 后完全关死
- **单向阀**：流量为负时强制置零

### 超压保护

当出站压力超过 10 MPa 时：
- 首站自动停泵（Hc1 → 0）
- 中间站旁通（泵不工作，H 连续、Q 连续）

## 修改参数复用

所有可调参数集中在 `pipeline&definition/parameters_definition.h` 中：

```cpp
namespace parameters_definition {
    const double density = 842.1;   // 流体密度 kg/m³
    const double gravity = 9.8;     // 重力加速度 m/s²
    const double D = 0.457;        // 管外径 m
    const double deta = 0.0071;    // 壁厚 m

    const double Dt = 1.0;         // 时间步长 s
    const int N1 = 120;            // 管段1网格数
    const int N2 = 80;             // 管段2网格数

    const double F_coeff = 0.0607; // 单位长度摩阻系数
    const double L1_Dx = 130000.0 / N1;  // 管段1空间步长 m
    const double L2_Dx = 88000.0 / N2;   // 管段2空间步长 m
}
```

**换用其他管道系统的步骤：**

1. 修改密度、管径、壁厚等基础参数
2. 重新计算水击波速 a，据此调整 N1、N2 使得 Δx ≈ a·Δt
3. 更新 F_coeff（根据雷诺数和管壁粗糙度用巴特涅夫公式手算）
4. 调整 `main.cpp` 中 `findSteadyStateQ0()` 的储罐水头、泵特性参数 (A₂, B₂)、末站背压等
5. 调整 `MOC_solver.cpp` 中泵扬程常数、超压保护阈值
6. 重新编译运行即可

## 项目结构

```
.
├── main.cpp                              # 主程序：稳态初始化 + 时间循环 + 输出
├── solver/
│   ├── MOC_solver.cpp                    # 特征线求解器（内节点 + 三个边界 + 超压保护）
│   └── MOC_solver.h
├── pipeline&definition/
│   ├── parameters_definition.h           # 物理参数命名空间
│   └── pipeline.h                        # PipelineState 结构体 (H, Q 向量)
├── plot_waterhammer.py                   # Python 图表脚本（读取 CSV → 生成 Chart.js HTML）
└── README.md
```

## 图表说明

HTML 页面包含暗色主题的 6 张交互式图表：

| 图表 | 横轴 | 纵轴 | 曲线 |
|---|---|---|---|
| 管段1水头时间线 | t (s) | H (m) | 首站出口 / 中点 / 中间站入口 |
| 管段2水头时间线 | t (s) | H (m) | 中间站出口 / 中点 / 末站 |
| 管段1流量时间线 | t (s) | Q (m³/s) | 同上三个节点 |
| 管段2流量时间线 | t (s) | Q (m³/s) | 同上三个节点 |
| 沿程水头分布 | x (km) | H (m) | 可按按钮切换时刻 |
| 沿程流量分布 | x (km) | Q (m³/s) | 同上 |

所有图表均可鼠标悬停查看数值、点击图例显示/隐藏曲线。

## 参考文献

输油管道水击分析与控制（2026-5章），特征线法数值求解瞬变流。