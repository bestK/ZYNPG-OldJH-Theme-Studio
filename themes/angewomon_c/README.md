# `angewomon_c` — 天女兽 · 光明景深圣域（纯 C99 `layout.so` 原生主题 · 实验性 ABI v2.1）

> [!NOTE]
> - **实验性原生插件（`native_plugin`）**：本目录面向实验性原生 C 宿主与 ABI v2.1 验证；当前 AE4 / AE5 量产固件使用 Schema v4 `custom_canvas` 引擎。
> - **测试签名说明**：`dist/*_signed.ztheme` 默认使用 RFC 8032 测试向量 1 的开发种子（`9d61b19d...`）签名，仅供宿主验签流程联调，非量产固件授权密钥。

基于 [`zeewho-labs/themes/themes/com.zeewho.style.angewomon`](https://github.com/zeewho-labs/themes/tree/main/themes/com.zeewho.style.angewomon) 移植的 MiniDash 原生 C99 动态库主题（ABI v2.1 `0x00020001`）：**零 `malloc`/`free`、零第三方图形库、静态背景预烘焙 + 严格不重叠 3 分区脏矩形增量刷新 + 完整 8 层 Depth Effect 景深与宿命对决战斗系统**。

![preview](preview.png)

## 移植特性

- **8 层 2.5D 景深与文字穿插合成管线**：
  - **Z0 远景圣穹**：深空紫蓝/运动暗绯/经济深海渐变、垂落数码进化圣光柱、焦外光斑与缓慢旋转的光明徽章。
  - **Z1 / Z4 3D 倾斜神圣数据光环与 24 点丝带功率波**：后半弧在天女兽身后、前半弧环绕身前，直接以 3D 透视椭圆呈现车速能量弧、游走钻光核、红区段、SOC 内环与双向丝带功率波。
  - **Z1.5 炽天使六翼圣光超载**：急加速或高功率爆发时绽放三对（六翼）S 弧弯曲飞羽光翼、双层反向旋转魔法曼陀罗星环与音爆波纹。
  - **Z2 / Z3.4 巨幅 230px 电量填充车速 + 前景穿插轮廓**：内置离线耳切三角剖分的粗体几何矢量数字表（`0..9`、`-`），按实时 SOC 液位上下分色填充，并在银盔与上翼交叠区叠绘前景镂空星光轮廓。
  - **Z3 八翼天女兽双姿态精灵**：预载优化版 560×560 RGBA 立绘（`angewomon_hero.png` / `angewomon_arrow.png`），低速优雅悬停，提速平滑切换神圣弓箭姿态并伴随拉弓蓄力、放弦后坐力、高速残影、Light-Wrap 环境光包边与底部融雾。
  - **Z3.5 无限火力连射 × 吸血魔兽 Boss 宿命对决**：18 km/h 起开启拉弓连射，车速越快攻速越狂飙，超长神圣/霜晶光箭配双金环与放弦音爆环轰击裂隙降临的巨幅吸血魔兽（`myotismon_boss.png`）；实时功率化作暴击跳字与十字受击光爆，打空血条触发 `KO!` 击杀连战与 8 秒清爽冷静期。
  - **Z4 无框浮光星轨遥测 & 菱形挡位扣**：左上剩余电量/10 颗光珠/续航/电压，右上暴击伤害/峰值暴击/峰值回充/电流或极速，左下双轮胎压与胎温，右下本次里程/时长/均速，中央黑曜石菱形 `P`/`D`/`R` 挡位扣与实时工况标（故障/回充/巡航/驻车/连射速率/BOOST）。
  - **Z5 前景 f/1.4 虚化光斑 & 顶底细金状态眉栏**：前景视差焦外光斑与升腾星尘；顶栏含 `ANGEWOMON`、时钟、转向灯箭头、`BLE` / `GPS` / `车速:车辆`、远近光/边撑提示与手机电量；底栏含总里程、电机/电池温度、电芯压差 `ΔmV` 与中文罗盘航向。
- **三档模式与 `callsign` 轻量配置标签**：
  - 默认跟随整车骑行模式：`0=ECO`（冷翡翠 `#34E5B8`）、`1=SPORT`（炽玫瑰粉 `#FF5CA8` × 鎏金 `#FFD06B`）、`2=STREET`（柔紫夜穹 × 玫瑰粉 `#FF72B6`）。
  - `[ECO]` / `[SPORT]` / `[STREET]`：锁定骑行模式配色。
  - `[NORINGS]` / `[NOBOKEH]` / `[NOBOW]` / `[NOTPMS]` / `[NOBARS]` / `[ZEROS]`：按需开关光环、前景虚化、弓箭与 Boss 战、胎压、顶底状态栏或前导零。

## 目录与产物

- `theme_angewomon.c`：纯 C99 主题源码（导出唯一符号 `minidash_theme_entry`）。
- `minidash_plugin_abi.h`：指向 `../common/minidash_plugin_abi.h` 的转发头。
- `theme.json`：Schema v3 `native_plugin` 主题清单。
- `assets/angewomon_hero.png`、`assets/angewomon_arrow.png`、`assets/myotismon_boss.png`：560×560 优化 RGBA 角色精灵图（单张 `<= 512 KiB`、尺寸 `<= 1024×600`）。
- `charset_zh.txt`：自动提取的汉字清单。
- `build_angewomon_theme.py`：一键交叉编译 ARMv7hf `layout.so`、校验精灵图规范与四道 ELF/GLIBC/零堆门禁、Ed25519 签名并打包 `.ztheme`。
- `dist/layout.so`：SPHE8368-U Cortex-A7 hardfp 动态库（`<= 96 KiB` P0 NVM 上限，`Flags: 0x5000400`，`GLIBC<=2.30`，0 堆符号）。
- `dist/angewomon_signed.ztheme` / `dist/angewomon_unsigned.ztheme`：签名与开发者模式未签名主题包。

## 构建命令

```powershell
# 在主题仓库根目录编译 ARMv7hf layout.so + Ed25519 签名 + 打包 .ztheme
python themes\angewomon_c\build_angewomon_theme.py
```
