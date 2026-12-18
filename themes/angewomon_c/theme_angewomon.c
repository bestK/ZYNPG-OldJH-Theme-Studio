/*
 * 天女兽 · 光明景深圣域 (com.zeewho.style.angewomon) — 纯 C99 零堆分配原生布局插件 (ABI v2.1)
 *
 * 移植自 zeewho-labs/themes/themes/com.zeewho.style.angewomon/theme.js
 * - 零 malloc / free，全部物理弹簧状态、24 点丝带功率历史、36 枚圣羽粒子池、
 *   48 发神圣/霜晶光箭弹幕池、12 道放弦冲击环、吸血魔兽 Boss 遭遇战状态、
 *   16 处十字受击光爆与 8 组暴击跳字均存放在固定结构体 AngewomonState 中
 * - 支持静态层预烘焙 (on_render_static) + 严格不重叠 3 分区脏矩形增量刷新 (on_render_dynamic)
 * - 完整复刻 8 层 Depth Effect 2.5D 景深合成管线：
 *   Z0 深空紫穹/圣光柱/焦外光斑/旋转光明徽章 -> Z1 后景 3D 倾斜神圣数据环与后层丝带功率波
 *   -> Z1.5 三对 S 弧炽天使圣光翼 + 双层反向旋转魔法曼陀罗 -> Z1.8 穿插背景大字
 *   -> Z2 人物后方 230px 巨幅电量填充矢量车速 + 光明徽章模式/倾角冠标
 *   -> Z3 八翼天女兽与神圣弓箭双姿态精灵(带拉弓蓄力/后坐力/高速残影/环境光包边/底部融雾)
 *   -> Z3.4 银盔与上翼交叠区前景镂空车速轮廓穿插
 *   -> Z3.5 双螺旋气流飘带/36 枚旋舞圣羽/动态紧绷余振弓弦/巨幅吸血魔兽 Boss/超长光箭弹幕/暴击飘字
 *   -> Z4 前景 3D 倾斜车速与电量光环/前景丝带功率波/四象限无框浮光遥测节点/黑曜石菱形挡位扣
 *   -> Z5 镜头前景 f/1.4 虚化光斑与升腾星尘 + 顶/底细金状态眉栏
 */

#include "minidash_plugin_abi.h"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DEG2RAD(d) ((d) * (float)(M_PI / 180.0))

#define ANG_POWER_HIST_LEN  24
#define ANG_MAX_FEATHERS    10
#define ANG_MAX_BOW_SHOTS   14
#define ANG_MAX_BOW_RINGS    4
#define ANG_MAX_IMPACTS      6
#define ANG_MAX_CRIT_POPUPS  6

/* ---------------- Pre-Triangulated Heavy Geometric Speed Digits (0..9, '-') ---------------- */

typedef struct { uint8_t x0, y0, x1, y1, x2, y2; } AngTriU8;
typedef struct { uint8_t x0, y0, x1, y1; } AngSegU8;
typedef struct { uint8_t x, y; } AngPtU8;
typedef struct { uint16_t pt_off; uint8_t pt_cnt; } AngRingSpan;
typedef struct {
    char     ch;
    uint16_t tri_off;
    uint8_t  tri_cnt;
    uint16_t seam_off;
    uint8_t  seam_cnt;
    uint8_t  ring_off;
    uint8_t  ring_cnt;
} AngGlyphMeta;

static const AngTriU8 kAngTris[315] = {
    { 65,  5, 99,  0,132,  5}, { 65,  5,132,  5,157, 21}, { 65,  5,157, 21,176, 53}, {176, 53,182,102,131,102}, {176, 53,131,102,130, 72}, {176, 53,130, 72,126, 54},
    {176, 53,126, 54,115, 36}, { 65,  5,176, 53,115, 36}, { 65,  5,115, 36, 99, 32}, { 65,  5, 99, 32, 83, 36}, { 65,  5, 83, 36, 76, 42}, { 65,  5, 76, 42, 68, 72},
    { 65,  5, 68, 72, 68,131}, {126,151,131,102,182,102}, {121,161,126,151,182,102}, {121,161,182,102,176,150}, {107,171,121,161,176,150}, {107,171,176,150,157,183},
    { 90,171,107,171,157,183}, { 90,171,157,183,132,198}, { 90,171,132,198, 99,200}, { 76,161, 90,171, 99,200}, { 76,161, 99,200, 65,198}, { 68,131, 76,161, 65,198},
    { 65,  5, 68,131, 65,198}, { 65,  5, 65,198, 38,181}, { 65,  5, 38,181, 21,150}, { 65,  5, 21,150, 15,101}, { 65,  5, 15,101, 21, 53}, { 21, 53, 40, 20, 65,  5},
    {142,  0,142,200, 92,200}, {142,  0, 92,200, 92, 56}, {142,  0, 92, 56, 63, 73}, {142,  0, 63, 73, 28, 85}, { 28, 85, 28, 50, 70, 32}, {142,  0, 28, 85, 70, 32},
    {142,  0, 70, 32, 89, 17}, { 89, 17,101,  0,142,  0}, { 84,165,182,165,182,200}, { 84,165,182,200,  9,200}, { 84,165,  9,200, 14,180}, { 84,165, 14,180, 26,162},
    { 84,165, 26,162, 47,141}, { 84,165, 47,141,122, 82}, { 84,165,122, 82,130, 70}, { 67, 48, 64, 63, 15, 59}, { 74, 39, 67, 48, 15, 59}, { 85, 33, 74, 39, 15, 59},
    { 85, 33, 15, 59, 24, 32}, {113, 33, 85, 33, 24, 32}, {113, 33, 24, 32, 42, 14}, {113, 33, 42, 14, 68,  3}, {124, 39,113, 33, 68,  3}, {124, 39, 68,  3,100,  0},
    {130, 47,124, 39,100,  0}, {130, 47,100,  0,134,  4}, {132, 58,130, 47,134,  4}, {132, 58,134,  4,160, 16}, {130, 70,132, 58,160, 16}, { 84,165,130, 70,160, 16},
    {160, 16,177, 34,182, 55}, {160, 16,182, 55,176, 81}, {160, 16,176, 81,156,107}, {160, 16,156,107, 88,159}, {160, 16, 88,159, 84,165}, { 22,170, 13,147, 61,143},
    { 22,170, 61,143, 65,155}, { 22,170, 65,155, 85,170}, { 22,170, 85,170, 98,172}, {100,107, 77,110, 82, 79}, {113,109,100,107, 82, 79}, {124,116,113,109, 82, 79},
    {124,116, 82, 79,100, 78}, {132,126,124,116,100, 78}, {132,126,100, 78,113, 72}, {132,126,113, 72,121, 64}, {132,126,121, 64,122, 44}, {134,139,132,126,122, 44},
    { 66, 47, 63, 58, 17, 52}, { 83, 33, 66, 47, 17, 52}, { 83, 33, 17, 52, 31, 23}, { 95, 31, 83, 33, 31, 23}, { 95, 31, 31, 23, 58,  6}, {116, 37, 95, 31, 58,  6},
    {116, 37, 58,  6, 97,  0}, {122, 44,116, 37, 97,  0}, {122, 44, 97,  0,129,  4}, {134,139,122, 44,129,  4}, {129,  4,155, 18,168, 34}, {129,  4,168, 34,173, 51},
    {129,  4,173, 51,164, 75}, {129,  4,164, 75,136, 93}, {134,139,129,  4,136, 93}, {134,139,136, 93,156, 99}, {131,152,134,139,156, 99}, {131,152,156, 99,171,109},
    {124,163,131,152,171,109}, {124,163,171,109,181,123}, {124,163,181,123,185,140}, {124,163,185,140,178,165}, { 98,172,124,163,178,165}, { 98,172,178,165,160,185},
    { 22,170, 98,172,160,185}, { 22,170,160,185,132,199}, { 22,170,132,199, 66,200}, { 66,200, 40,188, 22,170}, {160,200,112,200,112,160}, {112,160,  7,160,  7,126},
    {  7,126,118,  0,112, 58}, {  7,126,112, 58, 53,126}, {112,160,  7,126, 53,126}, {112,160, 53,126,112,126}, {160,200,112,160,112,126}, {160,200,112,126,112, 58},
    {160,200,112, 58,118,  0}, {118,  0,160,  0,160,126}, {160,126,192,126,192,160}, {160,126,192,160,160,160}, {118,  0,160,126,160,160}, {118,  0,160,160,160,200},
    { 25,171, 16,149, 65,145}, { 25,171, 65,145, 69,156}, { 25,171, 69,156, 89,171}, { 25,171, 89,171,101,173}, { 80,101, 62,112, 22,107}, {100, 97, 80,101, 22,107},
    { 47,  4,178,  4,178, 39}, { 47,  4,178, 39, 85, 39}, { 22,107, 47,  4, 85, 39}, { 22,107, 85, 39, 77, 73}, {100, 97, 22,107, 77, 73}, {116, 99,100, 97, 77, 73},
    {128,106,116, 99, 77, 73}, {128,106, 77, 73,111, 67}, {136,118,128,106,111, 67}, {136,118,111, 67,141, 71}, {138,134,136,118,141, 71}, {138,134,141, 71,166, 85},
    {136,151,138,134,166, 85}, {136,151,166, 85,183,106}, {128,163,136,151,183,106}, {128,163,183,106,189,133}, {116,170,128,163,189,133}, {116,170,189,133,185,156},
    {116,170,185,156,171,177}, {101,173,116,170,171,177}, { 25,171,101,173,171,177}, { 25,171,171,177,141,197}, { 25,171,141,197, 69,200}, { 69,200, 43,189, 25,171},
    {174, 28,183, 50,135, 54}, {174, 28,135, 54,132, 44}, {174, 28,132, 44,126, 37}, {174, 28,126, 37,106, 31}, { 66, 88, 87, 75,112, 71}, { 66, 88,112, 71,141, 75},
    { 66, 88,141, 75,165, 89}, { 66, 88,165, 89,182,110}, {182,110,187,136,139,136}, {182,110,139,136,136,119}, {182,110,136,119,129,108}, {182,110,129,108,118,101},
    { 66, 88,182,110,118,101}, { 66, 88,118,101,104, 99}, { 66, 88,104, 99, 91,101}, { 66, 88, 91,101, 80,107}, { 66, 88, 80,107, 73,118}, { 66, 88, 73,118, 71,133},
    {137,153,139,136,187,136}, {130,163,137,153,187,136}, {120,170,130,163,187,136}, {120,170,187,136,181,163}, {107,172,120,170,181,163}, {107,172,181,163,164,185},
    { 93,169,107,172,164,185}, { 93,169,164,185,138,199}, { 82,162, 93,169,138,199}, { 82,162,138,199, 69,198}, { 73,149, 82,162, 69,198}, { 71,133, 73,149, 69,198},
    { 66, 88, 71,133, 69,198}, { 66, 88, 69,198, 40,180}, { 71, 59, 66, 88, 40,180}, { 71, 59, 40,180, 21,149}, { 80, 42, 71, 59, 21,149}, { 80, 42, 21,149, 15,103},
    { 80, 42, 15,103, 22, 56}, { 92, 34, 80, 42, 22, 56}, { 92, 34, 22, 56, 41, 24}, {106, 31, 92, 34, 41, 24}, {174, 28,106, 31, 41, 24}, {174, 28, 41, 24, 71,  6},
    {174, 28, 71,  6,109,  0}, {174, 28,109,  0,136,  3}, {136,  3,158, 13,174, 28}, {128, 39, 15, 39, 15,  4}, {128, 39, 15,  4,184,  4}, {128, 39,184,  4,184, 31},
    {128, 39,184, 31,163, 51}, {128, 39,163, 51,142, 77}, {128, 39,142, 77,123,108}, {128, 39,123,108,109,140}, {128, 39,109,140,100,172}, {100,172, 97,200, 50,200},
    {128, 39,100,172, 50,200}, {128, 39, 50,200, 56,158}, {128, 39, 56,158, 72,116}, { 72,116, 96, 75,128, 39}, { 58, 93, 41, 85, 23, 64}, { 58, 93, 23, 64, 21, 51},
    { 58, 93, 21, 51, 26, 31}, { 58, 93, 26, 31, 41, 15}, { 58, 93, 41, 15, 65,  4}, { 65,  4, 98,  0,131,  4}, { 65,  4,131,  4,155, 15}, { 65,  4,155, 15,171, 31},
    { 65,  4,171, 31,176, 51}, { 65,  4,176, 51,173, 64}, {173, 64,166, 76,155, 86}, {173, 64,155, 86,140, 93}, {173, 64,140, 93,129, 54}, {173, 64,129, 54,127, 44},
    {173, 64,127, 44,121, 37}, { 65,  4,173, 64,121, 37}, { 65,  4,121, 37, 99, 30}, { 65,  4, 99, 30, 76, 37}, { 65,  4, 76, 37, 70, 44}, { 58, 93, 65,  4, 70, 44},
    { 58, 93, 70, 44, 68, 54}, { 58, 93, 68, 54, 70, 64}, { 58, 93, 70, 64, 76, 72}, { 58, 93, 76, 72, 86, 77}, { 58, 93, 86, 77,111, 77}, { 38,101, 58, 93,111, 77},
    {127, 64,129, 54,140, 93}, {121, 72,127, 64,140, 93}, {111, 77,121, 72,140, 93}, { 38,101,111, 77,140, 93}, { 38,101,140, 93,159,101}, {159,101,135,140,133,127},
    {159,101,133,127,125,117}, {159,101,125,117,113,111}, {159,101,113,111, 99,109}, { 38,101,159,101, 99,109}, { 38,101, 99,109, 83,111}, { 38,101, 83,111, 72,118},
    { 38,101, 72,118, 65,129}, { 38,101, 65,129, 63,139}, { 38,101, 63,139, 66,153}, {133,154,135,140,159,101}, {133,154,159,101,173,112}, {125,164,133,154,173,112},
    {125,164,173,112,181,126}, {125,164,181,126,184,141}, {114,171,125,164,184,141}, {114,171,184,141,178,166}, {100,173,114,171,178,166}, {100,173,178,166,161,186},
    { 85,171,100,173,161,186}, { 85,171,161,186,135,199}, { 85,171,135,199, 68,200}, { 74,164, 85,171, 68,200}, { 66,153, 74,164, 68,200}, { 38,101, 66,153, 68,200},
    { 38,101, 68,200, 42,189}, { 38,101, 42,189, 21,169}, { 38,101, 21,169, 14,143}, { 38,101, 14,143, 17,128}, { 17,128, 25,113, 38,101}, { 25,176, 16,154, 64,150},
    { 25,176, 64,150, 67,160}, { 25,176, 67,160, 73,167}, { 25,176, 73,167, 93,172}, {126, 85,128, 71,132,116}, {118, 96,126, 85,132,116}, {107,103,118, 96,132,116},
    { 94,105,107,103,132,116}, { 94,105,132,116,111,129}, { 70, 96, 94,105,111,129}, { 70, 96,111,129, 86,133}, { 62, 84, 70, 96, 86,133}, { 62, 84, 86,133, 58,128},
    { 60, 67, 62, 84, 58,128}, { 60, 67, 58,128, 33,115}, { 62, 51, 60, 67, 33,115}, { 62, 51, 33,115, 17, 94}, { 69, 40, 62, 51, 17, 94}, { 69, 40, 17, 94, 11, 67},
    { 79, 34, 69, 40, 11, 67}, { 79, 34, 11, 67, 17, 40}, { 92, 32, 79, 34, 17, 40}, { 92, 32, 17, 40, 35, 19}, {105, 34, 92, 32, 35, 19}, {105, 34, 35, 19, 61,  5},
    {105, 34, 61,  5, 94,  0}, {117, 42,105, 34, 94,  0}, {125, 54,117, 42, 94,  0}, {125, 54, 94,  0,130,  6}, {128, 71,125, 54,130,  6}, {132,116,128, 71,130,  6},
    {132,116,130,  6,158, 23}, {128,144,132,116,158, 23}, {128,144,158, 23,177, 54}, {119,161,128,144,177, 54}, {119,161,177, 54,183,101}, {119,161,183,101,177,148},
    {107,169,119,161,177,148}, {107,169,177,148,157,179}, { 93,172,107,169,157,179}, { 25,176, 93,172,157,179}, { 25,176,157,179,127,197}, { 25,176,127,197, 62,200},
    { 62,200, 40,191, 25,176}, {157,147, 60,147, 60,109}, { 60,109,157,109,157,147},
};
static const AngSegU8 kAngSeams[310] = {
    { 15,101, 65,  5}, { 21, 53, 65,  5}, { 21,150, 65,  5}, { 38,181, 65,  5}, { 65,  5, 65,198}, { 65,  5, 68, 72}, { 65,  5, 68,131}, { 65,  5, 76, 42},
    { 65,  5, 83, 36}, { 65,  5, 99, 32}, { 65,  5,115, 36}, { 65,  5,132,  5}, { 65,  5,157, 21}, { 65,  5,176, 53}, { 65,198, 68,131}, { 65,198, 76,161},
    { 76,161, 99,200}, { 90,171, 99,200}, { 90,171,132,198}, { 90,171,157,183}, {107,171,157,183}, {107,171,176,150}, {115, 36,176, 53}, {121,161,176,150},
    {121,161,182,102}, {126, 54,176, 53}, {126,151,182,102}, {130, 72,176, 53}, {131,102,176, 53}, {131,102,182,102}, { 28, 85, 70, 32}, { 28, 85,142,  0},
    { 63, 73,142,  0}, { 70, 32,142,  0}, { 89, 17,142,  0}, { 92, 56,142,  0}, { 92,200,142,  0}, {  9,200, 84,165}, { 14,180, 84,165}, { 15, 59, 67, 48},
    { 15, 59, 74, 39}, { 15, 59, 85, 33}, { 24, 32, 85, 33}, { 24, 32,113, 33}, { 26,162, 84,165}, { 42, 14,113, 33}, { 47,141, 84,165}, { 68,  3,113, 33},
    { 68,  3,124, 39}, { 84,165,122, 82}, { 84,165,130, 70}, { 84,165,160, 16}, { 84,165,182,200}, { 88,159,160, 16}, {100,  0,124, 39}, {100,  0,130, 47},
    {130, 47,134,  4}, {130, 70,160, 16}, {132, 58,134,  4}, {132, 58,160, 16}, {156,107,160, 16}, {160, 16,176, 81}, {160, 16,182, 55}, { 17, 52, 66, 47},
    { 17, 52, 83, 33}, { 22,170, 61,143}, { 22,170, 65,155}, { 22,170, 66,200}, { 22,170, 85,170}, { 22,170, 98,172}, { 22,170,132,199}, { 22,170,160,185},
    { 31, 23, 83, 33}, { 31, 23, 95, 31}, { 58,  6, 95, 31}, { 58,  6,116, 37}, { 82, 79,100,107}, { 82, 79,113,109}, { 82, 79,124,116}, { 97,  0,116, 37},
    { 97,  0,122, 44}, { 98,172,160,185}, { 98,172,178,165}, {100, 78,124,116}, {100, 78,132,126}, {113, 72,132,126}, {121, 64,132,126}, {122, 44,129,  4},
    {122, 44,132,126}, {122, 44,134,139}, {124,163,171,109}, {124,163,178,165}, {124,163,181,123}, {124,163,185,140}, {129,  4,134,139}, {129,  4,136, 93},
    {129,  4,164, 75}, {129,  4,168, 34}, {129,  4,173, 51}, {131,152,156, 99}, {131,152,171,109}, {134,139,136, 93}, {134,139,156, 99}, {  7,126, 53,126},
    {  7,126,112, 58}, {  7,126,112,160}, { 53,126,112,160}, {112, 58,118,  0}, {112, 58,160,200}, {112,126,112,160}, {112,126,160,200}, {112,160,160,200},
    {118,  0,160,126}, {118,  0,160,160}, {118,  0,160,200}, {160,126,160,160}, {160,126,192,160}, { 22,107, 77, 73}, { 22,107, 80,101}, { 22,107, 85, 39},
    { 22,107,100, 97}, { 25,171, 65,145}, { 25,171, 69,156}, { 25,171, 69,200}, { 25,171, 89,171}, { 25,171,101,173}, { 25,171,141,197}, { 25,171,171,177},
    { 47,  4, 85, 39}, { 47,  4,178, 39}, { 77, 73,100, 97}, { 77, 73,116, 99}, { 77, 73,128,106}, {101,173,171,177}, {111, 67,128,106}, {111, 67,136,118},
    {116,170,171,177}, {116,170,185,156}, {116,170,189,133}, {128,163,183,106}, {128,163,189,133}, {136,118,141, 71}, {136,151,166, 85}, {136,151,183,106},
    {138,134,141, 71}, {138,134,166, 85}, { 15,103, 80, 42}, { 21,149, 71, 59}, { 21,149, 80, 42}, { 22, 56, 80, 42}, { 22, 56, 92, 34}, { 40,180, 66, 88},
    { 40,180, 71, 59}, { 41, 24, 92, 34}, { 41, 24,106, 31}, { 41, 24,174, 28}, { 66, 88, 69,198}, { 66, 88, 71,133}, { 66, 88, 73,118}, { 66, 88, 80,107},
    { 66, 88, 91,101}, { 66, 88,104, 99}, { 66, 88,112, 71}, { 66, 88,118,101}, { 66, 88,141, 75}, { 66, 88,165, 89}, { 66, 88,182,110}, { 69,198, 71,133},
    { 69,198, 73,149}, { 69,198, 82,162}, { 71,  6,174, 28}, { 82,162,138,199}, { 93,169,138,199}, { 93,169,164,185}, {106, 31,174, 28}, {107,172,164,185},
    {107,172,181,163}, {109,  0,174, 28}, {118,101,182,110}, {120,170,181,163}, {120,170,187,136}, {126, 37,174, 28}, {129,108,182,110}, {130,163,187,136},
    {132, 44,174, 28}, {135, 54,174, 28}, {136,  3,174, 28}, {136,119,182,110}, {137,153,187,136}, {139,136,182,110}, {139,136,187,136}, { 15,  4,128, 39},
    { 50,200,100,172}, { 50,200,128, 39}, { 56,158,128, 39}, { 72,116,128, 39}, {100,172,128, 39}, {109,140,128, 39}, {123,108,128, 39}, {128, 39,142, 77},
    {128, 39,163, 51}, {128, 39,184,  4}, {128, 39,184, 31}, { 14,143, 38,101}, { 17,128, 38,101}, { 21, 51, 58, 93}, { 21,169, 38,101}, { 23, 64, 58, 93},
    { 26, 31, 58, 93}, { 38,101, 42,189}, { 38,101, 63,139}, { 38,101, 65,129}, { 38,101, 66,153}, { 38,101, 68,200}, { 38,101, 72,118}, { 38,101, 83,111},
    { 38,101, 99,109}, { 38,101,111, 77}, { 38,101,140, 93}, { 38,101,159,101}, { 41, 15, 58, 93}, { 58, 93, 65,  4}, { 58, 93, 68, 54}, { 58, 93, 70, 44},
    { 58, 93, 70, 64}, { 58, 93, 76, 72}, { 58, 93, 86, 77}, { 58, 93,111, 77}, { 65,  4, 70, 44}, { 65,  4, 76, 37}, { 65,  4, 99, 30}, { 65,  4,121, 37},
    { 65,  4,131,  4}, { 65,  4,155, 15}, { 65,  4,171, 31}, { 65,  4,173, 64}, { 65,  4,176, 51}, { 66,153, 68,200}, { 68,200, 74,164}, { 68,200, 85,171},
    { 85,171,135,199}, { 85,171,161,186}, { 99,109,159,101}, {100,173,161,186}, {100,173,178,166}, {111, 77,140, 93}, {113,111,159,101}, {114,171,178,166},
    {114,171,184,141}, {121, 37,173, 64}, {121, 72,140, 93}, {125,117,159,101}, {125,164,173,112}, {125,164,181,126}, {125,164,184,141}, {127, 44,173, 64},
    {127, 64,140, 93}, {129, 54,140, 93}, {129, 54,173, 64}, {133,127,159,101}, {133,154,159,101}, {133,154,173,112}, {135,140,159,101}, {140, 93,173, 64},
    {155, 86,173, 64}, { 11, 67, 69, 40}, { 11, 67, 79, 34}, { 17, 40, 79, 34}, { 17, 40, 92, 32}, { 17, 94, 62, 51}, { 17, 94, 69, 40}, { 25,176, 62,200},
    { 25,176, 64,150}, { 25,176, 67,160}, { 25,176, 73,167}, { 25,176, 93,172}, { 25,176,127,197}, { 25,176,157,179}, { 33,115, 60, 67}, { 33,115, 62, 51},
    { 35, 19, 92, 32}, { 35, 19,105, 34}, { 58,128, 60, 67}, { 58,128, 62, 84}, { 61,  5,105, 34}, { 62, 84, 86,133}, { 70, 96, 86,133}, { 70, 96,111,129},
    { 93,172,157,179}, { 94,  0,105, 34}, { 94,  0,117, 42}, { 94,  0,125, 54}, { 94,105,111,129}, { 94,105,132,116}, {107,103,132,116}, {107,169,157,179},
    {107,169,177,148}, {118, 96,132,116}, {119,161,177, 54}, {119,161,177,148}, {119,161,183,101}, {125, 54,130,  6}, {126, 85,132,116}, {128, 71,130,  6},
    {128, 71,132,116}, {128,144,158, 23}, {128,144,177, 54}, {130,  6,132,116}, {132,116,158, 23}, { 60,109,157,147},
};
static const AngPtU8 kAngRingPts[325] = {
    { 99,  0}, {132,  5}, {157, 21}, {176, 53}, {182,102}, {176,150}, {157,183}, {132,198}, { 99,200}, { 65,198}, { 38,181}, { 21,150},
    { 15,101}, { 21, 53}, { 40, 20}, { 65,  5}, { 99, 32}, { 83, 36}, { 76, 42}, { 68, 72}, { 68,131}, { 76,161}, { 90,171}, {107,171},
    {121,161}, {126,151}, {131,102}, {130, 72}, {126, 54}, {115, 36}, {142,200}, { 92,200}, { 92, 56}, { 63, 73}, { 28, 85}, { 28, 50},
    { 70, 32}, { 89, 17}, {101,  0}, {142,  0}, {182,165}, {182,200}, {  9,200}, { 14,180}, { 26,162}, { 47,141}, {122, 82}, {130, 70},
    {132, 58}, {130, 47}, {124, 39}, {113, 33}, { 85, 33}, { 74, 39}, { 67, 48}, { 64, 63}, { 15, 59}, { 24, 32}, { 42, 14}, { 68,  3},
    {100,  0}, {134,  4}, {160, 16}, {177, 34}, {182, 55}, {176, 81}, {156,107}, { 88,159}, { 84,165}, { 13,147}, { 61,143}, { 65,155},
    { 85,170}, { 98,172}, {124,163}, {131,152}, {134,139}, {132,126}, {124,116}, {113,109}, {100,107}, { 77,110}, { 82, 79}, {100, 78},
    {113, 72}, {121, 64}, {122, 44}, {116, 37}, { 95, 31}, { 83, 33}, { 66, 47}, { 63, 58}, { 17, 52}, { 31, 23}, { 58,  6}, { 97,  0},
    {129,  4}, {155, 18}, {168, 34}, {173, 51}, {164, 75}, {136, 93}, {156, 99}, {171,109}, {181,123}, {185,140}, {178,165}, {160,185},
    {132,199}, { 66,200}, { 40,188}, { 22,170}, {112,200}, {112,160}, {  7,160}, {  7,126}, {118,  0}, {160,  0}, {160,126}, {192,126},
    {192,160}, {160,160}, {160,200}, {112,126}, {112, 58}, { 53,126}, { 16,149}, { 65,145}, { 69,156}, { 89,171}, {101,173}, {116,170},
    {128,163}, {136,151}, {138,134}, {136,118}, {128,106}, {116, 99}, {100, 97}, { 80,101}, { 62,112}, { 22,107}, { 47,  4}, {178,  4},
    {178, 39}, { 85, 39}, { 77, 73}, {111, 67}, {141, 71}, {166, 85}, {183,106}, {189,133}, {185,156}, {171,177}, {141,197}, { 69,200},
    { 43,189}, { 25,171}, {183, 50}, {135, 54}, {132, 44}, {126, 37}, {106, 31}, { 92, 34}, { 80, 42}, { 71, 59}, { 66, 88}, { 87, 75},
    {112, 71}, {141, 75}, {165, 89}, {182,110}, {187,136}, {181,163}, {164,185}, {138,199}, { 69,198}, { 40,180}, { 21,149}, { 15,103},
    { 22, 56}, { 41, 24}, { 71,  6}, {109,  0}, {136,  3}, {158, 13}, {174, 28}, { 71,133}, { 73,149}, { 82,162}, { 93,169}, {107,172},
    {120,170}, {130,163}, {137,153}, {139,136}, {136,119}, {129,108}, {118,101}, {104, 99}, { 91,101}, { 80,107}, { 73,118}, { 15, 39},
    { 15,  4}, {184,  4}, {184, 31}, {163, 51}, {142, 77}, {123,108}, {109,140}, {100,172}, { 97,200}, { 50,200}, { 56,158}, { 72,116},
    { 96, 75}, {128, 39}, { 58, 93}, { 41, 85}, { 23, 64}, { 21, 51}, { 26, 31}, { 41, 15}, { 65,  4}, { 98,  0}, {131,  4}, {155, 15},
    {171, 31}, {176, 51}, {173, 64}, {166, 76}, {155, 86}, {140, 93}, {159,101}, {173,112}, {181,126}, {184,141}, {178,166}, {161,186},
    {135,199}, { 68,200}, { 42,189}, { 21,169}, { 14,143}, { 17,128}, { 25,113}, { 38,101}, { 63,139}, { 66,153}, { 74,164}, { 85,171},
    {100,173}, {114,171}, {125,164}, {133,154}, {135,140}, {133,127}, {125,117}, {113,111}, { 99,109}, { 83,111}, { 72,118}, { 65,129},
    { 68, 54}, { 70, 64}, { 76, 72}, { 86, 77}, {111, 77}, {121, 72}, {127, 64}, {129, 54}, {127, 44}, {121, 37}, { 99, 30}, { 76, 37},
    { 70, 44}, { 16,154}, { 64,150}, { 67,160}, { 73,167}, { 93,172}, {107,169}, {119,161}, {128,144}, {132,116}, {111,129}, { 86,133},
    { 58,128}, { 33,115}, { 17, 94}, { 11, 67}, { 17, 40}, { 35, 19}, { 61,  5}, { 94,  0}, {130,  6}, {158, 23}, {177, 54}, {183,101},
    {177,148}, {157,179}, {127,197}, { 62,200}, { 40,191}, { 25,176}, {128, 71}, {125, 54}, {117, 42}, {105, 34}, { 92, 32}, { 79, 34},
    { 69, 40}, { 62, 51}, { 60, 67}, { 62, 84}, { 70, 96}, { 94,105}, {107,103}, {118, 96}, {126, 85}, { 60,147}, { 60,109}, {157,109},
    {157,147},
};
static const AngRingSpan kAngRings[17] = {
    {  0u,16u}, { 16u,14u}, { 30u,10u}, { 40u,29u}, { 69u,43u}, {112u,11u}, {123u, 3u}, {126u,32u}, {158u,29u}, {187u,16u}, {203u,15u}, {218u,30u}, {248u,16u}, {264u,13u}, {277u,29u}, {306u,15u}, {321u, 4u},
};
static const AngGlyphMeta kAngGlyphs[11] = {
    {'0',   0u,  30u,   0u,  30u,  0u,  2u},
    {'1',  30u,   8u,  30u,   7u,  2u,  1u},
    {'2',  38u,  27u,  37u,  26u,  3u,  1u},
    {'3',  65u,  41u,  63u,  40u,  4u,  1u},
    {'4', 106u,  14u, 103u,  14u,  5u,  2u},
    {'5', 120u,  30u, 117u,  29u,  7u,  1u},
    {'6', 150u,  45u, 146u,  45u,  8u,  2u},
    {'7', 195u,  13u, 191u,  12u, 10u,  1u},
    {'8', 208u,  61u, 203u,  62u, 11u,  3u},
    {'9', 269u,  44u, 265u,  44u, 14u,  2u},
    {'-', 313u,   2u, 309u,   1u, 16u,  1u},
};


/* ---------------- Modes, Color Types, Pools & Plugin State ---------------- */

enum {
    ANG_MODE_FOLLOW = 0,
    ANG_MODE_STREET = 1,
    ANG_MODE_SPORT  = 2,
    ANG_MODE_ECO    = 3
};

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Rgb8;

typedef struct {
    int  mode_id;
    Rgb8 sky_top;
    Rgb8 sky_mid;
    Rgb8 sky_bot;
    Rgb8 rose;
    Rgb8 rose_bright;
    Rgb8 gold;
    Rgb8 gold_bright;
    Rgb8 primary;
    Rgb8 speed_fill;
    Rgb8 ribbon_a;
    Rgb8 ribbon_b;
    Rgb8 regen;
    Rgb8 danger;
    Rgb8 warn;
    Rgb8 info;
    Rgb8 text_primary;
    Rgb8 text_secondary;
    Rgb8 text_muted;
    Rgb8 scrim;
} AngPalette;

typedef struct {
    int forced_mode;
    int hide_rings;
    int hide_bokeh;
    int hide_bow;
    int hide_tpms;
    int hide_bars;
    int show_leading_zeros;
} AngOptions;

typedef struct {
    float x, y;
    float vx, vy;
    float lift;
    float rot, spin;
    float len;
    float age, life;
    uint8_t warm;
    float seed;
} SacredFeather;

typedef struct {
    float x, y;
    float vx, vy;
    float angle;
    float len, thick;
    float head_len, head_w;
    float age, life;
    uint8_t is_main;
    uint8_t is_frost;
    uint8_t warm;
} BowShot;

typedef struct {
    float x, y;
    float angle;
    float age, life;
    float r0, r1;
    uint8_t frost;
} BowRing;

typedef struct {
    float x, y;
    float age, life;
    float r;
    float rot;
    uint8_t frost;
    uint8_t mega;
} BossImpact;

typedef struct {
    float x, y;
    float vx, vy;
    float age, life;
    uint8_t mega;
    uint8_t frost;
    char text[16];
} CritPopup;

typedef struct {
    float W, H, u;
    int   top_h, bot_h;
    int   stage_top, bot_y;
    float sky_h;
    float hero_cx, hero_cy;
    float ring_r;
    float speed_y, speed_sz;
    float boss_x, boss_y, boss_r;
    MiniDashRect z_top;
    MiniDashRect z_stage;
    MiniDashRect z_bot;
} AngLayout;

typedef struct {
    float cx, cy, size, rot_deg, sx, sy, alpha;
} ArrowPose;

typedef struct {
    int      inited;
    int      has_first_sample;
    int      need_full;
    int      skip_restore;
    int      sprites_resolved;
    int32_t  spr_hero;
    int32_t  spr_arrow;
    int32_t  spr_boss;

    uint32_t last_now_ms;
    float    now_sec;

    float    smooth_speed;
    float    smooth_power;
    float    prev_raw_power;
    float    smooth_soc;
    float    peak_power_w;
    float    peak_regen_w;

    float    boost_mix;
    float    wing_surge;
    float    wing_burst_phase;
    float    brake_mix;
    float    regen_mix;

    float    bank_norm, bank_vel;
    float    para_x, para_vx;
    float    para_y, para_vy;

    /* 24-pt power ribbon wave history */
    float    power_hist[ANG_POWER_HIST_LEN];
    int      power_hist_inited;
    float    hist_timer;

    /* Rapid bow engine */
    float    bow_active_mix;
    float    bow_phase;
    float    bow_frenzy;
    float    bow_recoil;
    float    bow_string_vib;
    float    bow_aps;
    int      bow_fire_pending;
    uint32_t bow_shot_seq;
    BowShot  bow_shots[ANG_MAX_BOW_SHOTS];
    int      bow_shot_cnt;
    BowRing  bow_rings[ANG_MAX_BOW_RINGS];
    int      bow_ring_cnt;

    /* Myotismon Boss encounter */
    float    boss_max_hp;
    float    boss_hp;
    float    boss_hp_display;
    float    boss_hp_lag;
    float    boss_hit_flash;
    float    boss_knock_x;
    float    boss_shake_phase;
    float    boss_respawn_flash;
    float    boss_ko_banner_fx;
    float    boss_portal_fx;
    int      boss_present;
    float    boss_appear_mix;
    float    boss_linger_timer;
    float    boss_cooldown_timer;
    float    boss_crit_pulse;
    int      boss_ko_count;
    BossImpact boss_impacts[ANG_MAX_IMPACTS];
    int      boss_impact_cnt;
    CritPopup crit_popups[ANG_MAX_CRIT_POPUPS];
    int      crit_popup_cnt;
    uint32_t crit_seq;
    float    last_crit_popup_at;

    /* Sacred feather pool */
    SacredFeather wing_feathers[ANG_MAX_FEATHERS];
    int      wing_feather_cnt;
    float    feather_spawn_acc;
    uint32_t feather_seq;

    /* Cached zone hashes */
    uint32_t key_top;
    uint32_t key_stage;
    uint32_t key_bot;
    int      cached_w;
    int      cached_h;
} AngewomonState;

/* ---------------- Scalar & Color Utilities ---------------- */

static float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static float roundf_a(float v) {
    return v >= 0.0f ? floorf(v + 0.5f) : ceilf(v - 0.5f);
}

static float smoothstepf(float x) {
    float t = clampf(x, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

static float dampf(float cur, float target, float lambda, float dt) {
    return lerpf(cur, target, 1.0f - expf(-lambda * dt));
}

static void step_spring(float *pos, float *vel, float target,
                        float stiffness, float damping, float dt) {
    float sdt = clampf(dt, 0.001f, 0.04f);
    float force = (target - *pos) * stiffness - (*vel) * damping;
    *vel += force * sdt;
    *pos += (*vel) * sdt;
}

static uint8_t clamp_u8(float v) {
    if (v <= 0.0f) return 0u;
    if (v >= 255.0f) return 255u;
    return (uint8_t)(v + 0.5f);
}

static Rgb8 rgb8(uint8_t r, uint8_t g, uint8_t b) {
    Rgb8 c;
    c.r = r; c.g = g; c.b = b;
    return c;
}

static Rgb8 rgb_from_argb(uint32_t argb, Rgb8 fallback) {
    if ((argb & 0x00FFFFFFu) == 0u) return fallback;
    return rgb8((uint8_t)((argb >> 16) & 0xFFu),
                (uint8_t)((argb >> 8) & 0xFFu),
                (uint8_t)(argb & 0xFFu));
}

static Rgb8 mix_rgb(Rgb8 a, Rgb8 b, float t) {
    float k = clampf(t, 0.0f, 1.0f);
    return rgb8(clamp_u8((float)a.r + ((float)b.r - (float)a.r) * k),
                clamp_u8((float)a.g + ((float)b.g - (float)a.g) * k),
                clamp_u8((float)a.b + ((float)b.b - (float)a.b) * k));
}

static uint32_t rgba_c(Rgb8 c, float alpha01) {
    return md_argb(clamp_u8(clampf(alpha01, 0.0f, 1.0f) * 255.0f), c.r, c.g, c.b);
}

static uint32_t fnv1a_u32(uint32_t h, uint32_t v) {
    h ^= (v & 0xFFu);         h *= 16777619u;
    h ^= ((v >> 8) & 0xFFu);  h *= 16777619u;
    h ^= ((v >> 16) & 0xFFu); h *= 16777619u;
    h ^= ((v >> 24) & 0xFFu); h *= 16777619u;
    return h;
}

static int validate_host_api(const MiniDashHostApi *api) {
    if (!api) return 0;
    if (api->struct_size < (uint32_t)offsetof(MiniDashHostApi, restore_static_rect)) return 0;
    if (!api->clear_grad_v3 || !api->fill_grad_h || !api->fill_round_rect ||
        !api->stroke_round_rect || !api->fill_circle || !api->stroke_circle ||
        !api->draw_line || !api->draw_arc || !api->fill_triangle ||
        !api->draw_radial_glow || !api->draw_text || !api->measure_text_w) {
        return 0;
    }
    return 1;
}

static int has_ext_api(const MiniDashHostApi *api) {
    return api != NULL && api->struct_size >= (uint32_t)sizeof(MiniDashHostApi);
}

static void safe_set_clip(MiniDashHostCtx *ctx, const MiniDashHostApi *api, MiniDashRect r) {
    if (has_ext_api(api) && api->set_clip_rect != NULL) {
        api->set_clip_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

static void safe_reset_clip(MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (has_ext_api(api) && api->set_clip_rect != NULL) {
        api->set_clip_rect(ctx, 0, 0, 0, 0);
    }
}

static MiniDashRect rect_intersect(MiniDashRect a, MiniDashRect b) {
    int x0 = (a.x > b.x) ? a.x : b.x;
    int y0 = (a.y > b.y) ? a.y : b.y;
    int x1 = ((a.x + a.w) < (b.x + b.w)) ? (a.x + a.w) : (b.x + b.w);
    int y1 = ((a.y + a.h) < (b.y + b.h)) ? (a.y + a.h) : (b.y + b.h);
    MiniDashRect out;
    out.x = (int16_t)x0;
    out.y = (int16_t)y0;
    out.w = (int16_t)((x1 > x0) ? (x1 - x0) : 0);
    out.h = (int16_t)((y1 > y0) ? (y1 - y0) : 0);
    return out;
}

static void safe_fill_grad_v(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             float x, float y, float w, float h, float r,
                             uint32_t c_top, uint32_t c_bot) {
    if (w <= 0.5f || h <= 0.5f) return;
    if (has_ext_api(api) && api->fill_grad_v != NULL) {
        api->fill_grad_v(ctx, x, y, w, h, r, c_top, c_bot);
    } else {
        api->fill_round_rect(ctx, x, y, w, h, r, c_bot);
    }
}

static void safe_elliptical_glow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 float cx, float cy, float rx, float ry,
                                 float rot_deg, uint32_t inner_argb) {
    if (rx <= 1.0f || ry <= 1.0f || (inner_argb >> 24) == 0u) return;
    if (has_ext_api(api) && api->draw_elliptical_glow != NULL) {
        api->draw_elliptical_glow(ctx, cx, cy, rx, ry, rot_deg, inner_argb);
    } else {
        api->draw_radial_glow(ctx, cx, cy, minf(rx, ry), inner_argb);
    }
}

static int safe_draw_sprite(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            int32_t spr, float cx, float cy, float w, float h,
                            uint8_t alpha, float rot_deg) {
    if (spr >= 0 && alpha > 0u && w > 1.0f && h > 1.0f &&
        has_ext_api(api) && api->draw_sprite_rect != NULL) {
        api->draw_sprite_rect(ctx, spr, cx - w * 0.5f, cy - h * 0.5f, w, h, alpha, rot_deg);
        return 1;
    }
    return 0;
}

/*
 * LUT-cache-friendly radial glow wrapper:
 * Host get_radial_glow_lut() caches only 24 (radius, alpha) pairs.
 * Snapping dynamic calls into 4 radii x 3 alpha tiers = 12 slots guarantees
 * 100% LUT cache hit rate (zero per-frame heap/sqrt recomputation!).
 */
static void fast_radial_glow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             float cx, float cy, float r, Rgb8 col, float alpha01) {
    if (alpha01 < 0.04f || r < 4.0f) return;
    float qr;
    if (r < 18.0f)      qr = 12.0f;
    else if (r < 38.0f) qr = 24.0f;
    else if (r < 74.0f) qr = 52.0f;
    else                qr = 96.0f;

    uint8_t qa;
    if (alpha01 < 0.24f)      qa = 38u;
    else if (alpha01 < 0.56f) qa = 94u;
    else                      qa = 168u;

    api->draw_radial_glow(ctx, cx, cy, qr, md_argb(qa, col.r, col.g, col.b));
}

static void resolve_sprites(AngewomonState *st, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (st->sprites_resolved) return;
    st->spr_hero  = -1;
    st->spr_arrow = -1;
    st->spr_boss  = -1;
    if (api && api->find_sprite != NULL) {
        st->spr_hero = api->find_sprite(ctx, "assets/angewomon_hero.png");
        if (st->spr_hero < 0) st->spr_hero = api->find_sprite(ctx, "angewomon_hero.png");

        st->spr_arrow = api->find_sprite(ctx, "assets/angewomon_arrow.png");
        if (st->spr_arrow < 0) st->spr_arrow = api->find_sprite(ctx, "angewomon_arrow.png");

        st->spr_boss = api->find_sprite(ctx, "assets/myotismon_boss.png");
        if (st->spr_boss < 0) st->spr_boss = api->find_sprite(ctx, "myotismon_boss.png");
    }
    st->sprites_resolved = 1;
}

/* ---------------- Callsign Options & Mode Palette ---------------- */

static int ascii_toupper(int c) {
    return (c >= 'a' && c <= 'z') ? (c - 'a' + 'A') : c;
}

static int str_contains_ci(const char *hay, const char *needle) {
    if (!hay || !needle || !needle[0]) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; ++p) {
        size_t k = 0;
        while (k < nlen && p[k] &&
               ascii_toupper((unsigned char)p[k]) == ascii_toupper((unsigned char)needle[k])) {
            ++k;
        }
        if (k == nlen) return 1;
    }
    return 0;
}

static void parse_options(const MiniDashTelemetry *t, AngOptions *opt) {
    memset(opt, 0, sizeof(*opt));
    const char *cs = (t && t->callsign[0]) ? t->callsign : "";
    if (str_contains_ci(cs, "[ECO]"))          opt->forced_mode = ANG_MODE_ECO;
    else if (str_contains_ci(cs, "[SPORT]"))   opt->forced_mode = ANG_MODE_SPORT;
    else if (str_contains_ci(cs, "[STREET]"))  opt->forced_mode = ANG_MODE_STREET;

    if (str_contains_ci(cs, "[NORINGS]"))      opt->hide_rings = 1;
    if (str_contains_ci(cs, "[NOBOKEH]"))      opt->hide_bokeh = 1;
    if (str_contains_ci(cs, "[NOBOW]"))        opt->hide_bow = 1;
    if (str_contains_ci(cs, "[NOTPMS]"))       opt->hide_tpms = 1;
    if (str_contains_ci(cs, "[NOBARS]"))       opt->hide_bars = 1;
    if (str_contains_ci(cs, "[ZEROS]"))        opt->show_leading_zeros = 1;
}

static int resolve_mode(const MiniDashTelemetry *t, const AngOptions *opt) {
    if (opt->forced_mode != ANG_MODE_FOLLOW) return opt->forced_mode;
    if (!t) return ANG_MODE_STREET;
    if (t->driving_mode == 0u) return ANG_MODE_ECO;
    if (t->driving_mode == 1u) return ANG_MODE_SPORT;
    return ANG_MODE_STREET;
}

static void build_palette(int mode_id, const MiniDashTelemetry *t, int is_boost, AngPalette *p) {
    Rgb8 def_rose = rgb8(255, 114, 182);
    Rgb8 def_gold = rgb8(245, 202, 120);
    Rgb8 rose = t ? rgb_from_argb(t->accent_primary, def_rose) : def_rose;
    Rgb8 gold = t ? rgb_from_argb(t->accent_gold, def_gold) : def_gold;

    p->mode_id = mode_id;
    p->regen   = rgb8(52, 238, 180);
    p->warn    = rgb8(245, 158, 11);
    p->info    = rgb8(100, 210, 255);

    if (mode_id == ANG_MODE_ECO) {
        Rgb8 mint = rgb8(52, 229, 184);
        p->sky_top        = rgb8(5, 14, 27);
        p->sky_mid        = rgb8(11, 30, 48);
        p->sky_bot        = rgb8(3, 6, 14);
        p->rose           = rose;
        p->rose_bright    = mix_rgb(rose, rgb8(255, 245, 250), 0.56f);
        p->gold           = gold;
        p->gold_bright    = mix_rgb(gold, rgb8(255, 252, 238), 0.56f);
        p->primary        = mint;
        p->speed_fill     = mint;
        p->ribbon_a       = mint;
        p->ribbon_b       = gold;
        p->danger         = rgb8(255, 77, 106);
        p->info           = rgb8(92, 214, 255);
        p->text_primary   = rgb8(247, 251, 255);
        p->text_secondary = rgb8(202, 220, 239);
        p->text_muted     = rgb8(134, 160, 188);
        p->scrim          = rgb8(5, 13, 24);
    } else if (mode_id == ANG_MODE_SPORT) {
        Rgb8 blaze = is_boost ? rgb8(255, 92, 168) : rose;
        p->sky_top        = is_boost ? rgb8(22, 6, 23) : rgb8(15, 7, 26);
        p->sky_mid        = is_boost ? rgb8(42, 12, 42) : rgb8(28, 14, 50);
        p->sky_bot        = rgb8(5, 2, 10);
        p->rose           = blaze;
        p->rose_bright    = rgb8(255, 221, 240);
        p->gold           = rgb8(255, 208, 107);
        p->gold_bright    = rgb8(255, 246, 214);
        p->primary        = blaze;
        p->speed_fill     = rgb8(255, 208, 107);
        p->ribbon_a       = blaze;
        p->ribbon_b       = rgb8(255, 208, 107);
        p->danger         = rgb8(255, 62, 98);
        p->warn           = rgb8(255, 176, 32);
        p->text_primary   = rgb8(255, 249, 252);
        p->text_secondary = rgb8(238, 210, 226);
        p->text_muted     = rgb8(174, 141, 165);
        p->scrim          = rgb8(16, 5, 18);
    } else {
        p->sky_top        = rgb8(8, 6, 24);
        p->sky_mid        = rgb8(21, 13, 48);
        p->sky_bot        = rgb8(4, 3, 13);
        p->rose           = rose;
        p->rose_bright    = mix_rgb(rose, rgb8(255, 245, 250), 0.56f);
        p->gold           = gold;
        p->gold_bright    = mix_rgb(gold, rgb8(255, 252, 238), 0.56f);
        p->primary        = rose;
        p->speed_fill     = rose;
        p->ribbon_a       = rose;
        p->ribbon_b       = gold;
        p->danger         = rgb8(255, 77, 106);
        p->text_primary   = rgb8(255, 249, 253);
        p->text_secondary = rgb8(223, 211, 238);
        p->text_muted     = rgb8(152, 139, 180);
        p->scrim          = rgb8(9, 6, 22);
    }
}

/* ---------------- Layout Computation ---------------- */

static void compute_layout(const MiniDashTelemetry *t, const AngOptions *opt, AngLayout *L) {
    int iw = (t && t->screen_w > 0u) ? (int)t->screen_w : 1024;
    int ih = (t && t->screen_h > 0u) ? (int)t->screen_h : 600;
    L->W = (float)iw;
    L->H = (float)ih;
    L->u = minf(L->W / 1024.0f, L->H / 600.0f);

    L->top_h     = opt->hide_bars ? 0 : (int)roundf_a(clampf(L->H * 0.066f, 28.0f * L->u, 38.0f * L->u));
    L->bot_h     = opt->hide_bars ? 0 : (int)roundf_a(clampf(L->H * 0.060f, 26.0f * L->u, 34.0f * L->u));
    L->stage_top = L->top_h;
    L->bot_y     = ih - L->bot_h;
    L->sky_h     = maxf(160.0f, (float)(L->bot_y - L->stage_top));

    L->hero_cx  = L->W * 0.5f;
    L->hero_cy  = (float)L->stage_top + L->sky_h * 0.635f;
    L->ring_r   = minf(L->W * 0.30f, L->sky_h * 0.55f);
    L->speed_y  = (float)L->stage_top + L->sky_h * 0.255f;
    L->speed_sz = minf(L->W * 0.25f, L->sky_h * 0.44f);

    L->boss_x = L->W - maxf(134.0f * L->u, L->W * 0.145f);
    L->boss_y = (float)L->stage_top + L->sky_h * 0.575f;
    L->boss_r = minf(L->W * 0.092f, L->sky_h * 0.168f);

    L->z_top.x = 0; L->z_top.y = 0;
    L->z_top.w = (int16_t)iw; L->z_top.h = (int16_t)L->top_h;

    L->z_stage.x = 0; L->z_stage.y = (int16_t)L->stage_top;
    L->z_stage.w = (int16_t)iw; L->z_stage.h = (int16_t)(L->bot_y - L->stage_top);

    L->z_bot.x = 0; L->z_bot.y = (int16_t)L->bot_y;
    L->z_bot.w = (int16_t)iw; L->z_bot.h = (int16_t)L->bot_h;
}

/* ---------------- Vector Drawing Primitives ---------------- */

/* Digimon Crest of Light (8-petal slender holy cross-star) */
static void draw_light_crest(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                             float cx, float cy, float r, float rot_rad,
                             Rgb8 col, float alpha, float glow_alpha) {
    if (alpha <= 0.02f || r < 1.5f) return;
    if (glow_alpha > 0.03f) {
        fast_radial_glow(ctx, api, cx, cy, r * 2.4f, col, glow_alpha * alpha);
    }
    uint32_t c_petal = rgba_c(col, alpha);
    for (int i = 0; i < 8; ++i) {
        float a = rot_rad + ((float)i / 8.0f) * (float)(M_PI * 2.0) - (float)(M_PI * 0.5);
        int is_card = (i % 2 == 0);
        float r0 = r * 0.22f;
        float r1 = r * (is_card ? 1.15f : 0.72f);
        float ha = is_card ? 0.14f : 0.09f;
        api->fill_triangle(ctx,
                           cx + cosf(a - ha) * r0, cy + sinf(a - ha) * r0,
                           cx + cosf(a) * r1,      cy + sinf(a) * r1,
                           cx + cosf(a + ha) * r0, cy + sinf(a + ha) * r0,
                           c_petal);
    }
    Rgb8 core = (glow_alpha > 0.01f) ? rgb8(255, 253, 248) : col;
    api->fill_circle(ctx, cx, cy, r * 0.24f, rgba_c(core, alpha));
}

/* 4-point tapered diamond star sparkle (4 tiny triangles + cached glow) */
static void draw_diamond_sparkle(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 float x, float y, float r, Rgb8 col, float alpha) {
    if (alpha < 0.04f || r < 1.8f) return;
    float arm = r * 1.18f;
    float mid = maxf(0.8f, r * 0.22f);
    fast_radial_glow(ctx, api, x, y, r * 2.0f, col, alpha * 0.50f);
    uint32_t c_core = rgba_c(rgb8(255, 253, 249), alpha * 0.96f);
    api->fill_triangle(ctx, x, y - arm, x + mid, y, x - mid, y, c_core);
    api->fill_triangle(ctx, x, y + arm, x - mid, y, x + mid, y, c_core);
    api->fill_triangle(ctx, x + arm, y, x, y + mid, x, y - mid, c_core);
    api->fill_triangle(ctx, x - arm, y, x, y - mid, x, y + mid, c_core);
}

/* Rotated ellipse stroke (supports solid or dashed arcs in degrees) */
static void stroke_tilted_ellipse_arc(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      float cx, float cy, float rx, float ry,
                                      float tilt_deg, float start_deg, float end_deg,
                                      float thickness, uint32_t argb, int dashed) {
    if ((argb >> 24) == 0u || rx <= 1.0f || ry <= 1.0f || thickness <= 0.1f) return;
    float sweep = end_deg - start_deg;
    if (fabsf(sweep) < 0.2f) return;
    float max_r = maxf(rx, ry);
    float step_deg = (max_r < 55.0f) ? 30.0f : ((max_r < 140.0f) ? 20.0f : 15.0f);
    int segs = (int)ceilf(fabsf(sweep) / step_deg);
    if (segs < 5) segs = 5;
    if (segs > 24) segs = 24;
    float tr = DEG2RAD(tilt_deg);
    float ct = cosf(tr), st = sinf(tr);

    float a0 = DEG2RAD(start_deg);
    float lx0 = cosf(a0) * rx;
    float ly0 = sinf(a0) * ry;
    float px = cx + lx0 * ct - ly0 * st;
    float py = cy + lx0 * st + ly0 * ct;

    for (int i = 1; i <= segs; ++i) {
        float a = DEG2RAD(start_deg + sweep * ((float)i / (float)segs));
        float lx = cosf(a) * rx;
        float ly = sinf(a) * ry;
        float nx = cx + lx * ct - ly * st;
        float ny = cy + lx * st + ly * ct;
        if (!dashed || ((i & 1) == 1)) {
            api->draw_line(ctx, px, py, nx, ny, thickness, argb);
        }
        px = nx;
        py = ny;
    }
}

/* Sacred spinning feather glyph (2 triangles + golden rachis spine) */
static void draw_sacred_feather(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                float x, float y, float len, float rot_deg,
                                float alpha, Rgb8 tint, Rgb8 gold, float u) {
    if (alpha < 0.04f || len < 3.5f) return;
    float w = len * 0.28f;
    float r = DEG2RAD(rot_deg);
    float c = cosf(r), s = sinf(r);
#define FX(lx, ly) (x + (lx) * c - (ly) * s)
#define FY(lx, ly) (y + (lx) * s + (ly) * c)

    uint32_t c_vane = rgba_c(mix_rgb(rgb8(255, 253, 251), tint, 0.22f), alpha * 0.92f);
    float vx0 = FX(-len * 0.52f, 0.0f), vy0 = FY(-len * 0.52f, 0.0f);
    float vx1 = FX(-len * 0.06f, -w * 0.85f), vy1 = FY(-len * 0.06f, -w * 0.85f);
    float vx2 = FX( len * 0.54f, -w * 0.10f), vy2 = FY( len * 0.54f, -w * 0.10f);
    float vx3 = FX(-len * 0.04f,  w * 0.72f), vy3 = FY(-len * 0.04f,  w * 0.72f);
    api->fill_triangle(ctx, vx0, vy0, vx1, vy1, vx2, vy2, c_vane);
    api->fill_triangle(ctx, vx0, vy0, vx2, vy2, vx3, vy3, c_vane);

    api->draw_line(ctx,
                   FX(-len * 0.56f, 0.0f), FY(-len * 0.56f, 0.0f),
                   FX( len * 0.48f, -w * 0.10f), FY(len * 0.48f, -w * 0.10f),
                   maxf(0.9f, 1.3f * u), rgba_c(gold, alpha * 0.90f));
#undef FX
#undef FY
}

/* ---------------- Giant Vector Speed Digit Renderer ---------------- */

static const AngGlyphMeta *find_ang_glyph(char ch) {
    for (size_t i = 0; i < sizeof(kAngGlyphs) / sizeof(kAngGlyphs[0]); ++i) {
        if (kAngGlyphs[i].ch == ch) return &kAngGlyphs[i];
    }
    return &kAngGlyphs[10];
}

static void draw_ang_glyph_fill(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                const AngGlyphMeta *gm,
                                float x0, float y0, float w, float h, float skew,
                                float clip_y0, float clip_y1, uint32_t fill_col) {
    uint8_t fa = (uint8_t)((fill_col >> 24) & 0xFFu);
    if (fa == 0u) return;
    float sx = w * 0.005f;
    float sy = h * 0.005f;
    float mid_y = h * 0.5f;

    for (uint8_t i = 0; i < gm->tri_cnt; ++i) {
        const AngTriU8 *tr = &kAngTris[gm->tri_off + i];
        float ty0 = (float)tr->y0 * sy, ty1 = (float)tr->y1 * sy, ty2 = (float)tr->y2 * sy;
        float wy0 = y0 + ty0, wy1 = y0 + ty1, wy2 = y0 + ty2;
        if (maxf(wy0, maxf(wy1, wy2)) < clip_y0 || minf(wy0, minf(wy1, wy2)) > clip_y1) continue;
        float tx0 = x0 + (float)tr->x0 * sx + (ty0 - mid_y) * skew;
        float tx1 = x0 + (float)tr->x1 * sx + (ty1 - mid_y) * skew;
        float tx2 = x0 + (float)tr->x2 * sx + (ty2 - mid_y) * skew;
        api->fill_triangle(ctx, tx0, wy0, tx1, wy1, tx2, wy2, fill_col);
    }

    if (fa >= 240u && h >= 20.0f) {
        float seam_lw = minf(1.5f, maxf(1.0f, h * 0.0085f));
        float inset   = seam_lw * 0.65f;
        for (uint8_t i = 0; i < gm->seam_cnt; ++i) {
            const AngSegU8 *sg = &kAngSeams[gm->seam_off + i];
            float ay = (float)sg->y0 * sy, by = (float)sg->y1 * sy;
            float way = y0 + ay, wby = y0 + by;
            if (maxf(way, wby) < clip_y0 || minf(way, wby) > clip_y1) continue;
            float ax = x0 + (float)sg->x0 * sx + (ay - mid_y) * skew;
            float bx = x0 + (float)sg->x1 * sx + (by - mid_y) * skew;
            float dx = bx - ax, dy = by - ay;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > inset * 2.2f) {
                float ux = (dx / len) * inset;
                float uy = (dy / len) * inset;
                api->draw_line(ctx, ax + ux, way + uy, bx - ux, wby - uy, seam_lw, fill_col);
            }
        }
    }
}

static void draw_ang_glyph_stroke(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                  const AngGlyphMeta *gm,
                                  float x0, float y0, float w, float h, float skew,
                                  float clip_y0, float clip_y1,
                                  uint32_t stroke_col, float stroke_lw) {
    if (((stroke_col >> 24) & 0xFFu) == 0u || stroke_lw <= 0.1f) return;
    float sx = w * 0.005f;
    float sy = h * 0.005f;
    float mid_y = h * 0.5f;

    for (uint8_t r = 0; r < gm->ring_cnt; ++r) {
        const AngRingSpan *rs = &kAngRings[gm->ring_off + r];
        for (uint8_t k = 0; k < rs->pt_cnt; ++k) {
            const AngPtU8 *pa = &kAngRingPts[rs->pt_off + k];
            const AngPtU8 *pb = &kAngRingPts[rs->pt_off + ((k + 1u) % rs->pt_cnt)];
            float ay = (float)pa->y * sy, by = (float)pb->y * sy;
            float way = y0 + ay, wby = y0 + by;
            if (maxf(way, wby) < clip_y0 || minf(way, wby) > clip_y1) continue;
            float ax = x0 + (float)pa->x * sx + (ay - mid_y) * skew;
            float bx = x0 + (float)pb->x * sx + (by - mid_y) * skew;
            api->draw_line(ctx, ax, way, bx, wby, stroke_lw, stroke_col);
        }
    }
}

static void draw_speed_string_fill(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                   const char *str, float cx, float cy,
                                   float glyph_w, float glyph_h, float adv, float skew,
                                   float clip_y0, float clip_y1, uint32_t fill_col) {
    size_t len = strlen(str);
    if (len == 0u) return;
    float total_w = glyph_w + (float)(len - 1u) * adv;
    float x_start = cx - total_w * 0.5f;
    float y0 = cy - glyph_h * 0.5f;
    for (size_t i = 0; i < len; ++i) {
        const AngGlyphMeta *gm = find_ang_glyph(str[i]);
        draw_ang_glyph_fill(ctx, api, gm, x_start + (float)i * adv, y0, glyph_w, glyph_h, skew,
                            clip_y0, clip_y1, fill_col);
    }
}

static void draw_speed_string_stroke(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     const char *str, float cx, float cy,
                                     float glyph_w, float glyph_h, float adv, float skew,
                                     float clip_y0, float clip_y1,
                                     uint32_t stroke_col, float stroke_lw) {
    size_t len = strlen(str);
    if (len == 0u) return;
    float total_w = glyph_w + (float)(len - 1u) * adv;
    float x_start = cx - total_w * 0.5f;
    float y0 = cy - glyph_h * 0.5f;
    for (size_t i = 0; i < len; ++i) {
        const AngGlyphMeta *gm = find_ang_glyph(str[i]);
        draw_ang_glyph_stroke(ctx, api, gm, x_start + (float)i * adv, y0, glyph_w, glyph_h, skew,
                              clip_y0, clip_y1, stroke_col, stroke_lw);
    }
}

/* ---------------- Z-Layer 0: Far Depth Backdrop ---------------- */

static void draw_z0_far_backdrop(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 const AngLayout *L, const AngewomonState *st,
                                 const AngPalette *pal, float power_ratio) {
    float u = L->u;
    float boost = st->boost_mix;
    float regen = st->regen_mix;
    float now   = st->now_sec;
    float far_x = -st->para_x * 24.0f * u;
    float far_y = -st->para_y * 14.0f * u;

    /* 1. LUT-cached volumetric mode accent (zero full-screen 540k-px alpha fill!) */
    if (pal->mode_id == ANG_MODE_ECO) {
        fast_radial_glow(ctx, api, L->hero_cx - 160.0f * u, L->hero_cy - 30.0f * u, 96.0f * u, pal->regen, 0.18f);
        fast_radial_glow(ctx, api, L->hero_cx + 160.0f * u, L->hero_cy - 30.0f * u, 96.0f * u, pal->regen, 0.18f);
    } else if (regen > 0.25f) {
        fast_radial_glow(ctx, api, L->hero_cx + far_x * 0.5f, L->hero_cy - 20.0f * u + far_y * 0.5f,
                         96.0f * u, pal->regen, 0.24f * regen);
    } else if (boost > 0.12f || power_ratio > 0.40f) {
        float inten = maxf(boost, (power_ratio - 0.40f) * 0.8f);
        fast_radial_glow(ctx, api, L->hero_cx + far_x * 0.5f, L->hero_cy - 24.0f * u + far_y * 0.5f,
                         96.0f * u, pal->rose, 0.24f * inten);
    }

    /* 2. Drifting far bokeh orbs (3 LUT-cached orbs) */
    static const struct { float x, y, r, spd; int warm; } kOrbs[3] = {
        { 0.14f, 0.24f, 24.0f, 0.60f, 0 },
        { 0.85f, 0.24f, 24.0f, 0.50f, 1 },
        { 0.23f, 0.76f, 24.0f, 0.70f, 1 }
    };
    for (int i = 0; i < 3; ++i) {
        float ox = L->W * kOrbs[i].x + far_x + sinf(now * kOrbs[i].spd + (float)i * 2.3f) * 12.0f * u;
        float oy = L->H * kOrbs[i].y + far_y + cosf(now * kOrbs[i].spd * 0.8f + (float)i * 1.7f) * 8.0f * u;
        float oa = 0.11f + 0.05f * sinf(now * 1.5f + (float)i) + boost * 0.06f;
        fast_radial_glow(ctx, api, ox, oy, kOrbs[i].r * u,
                         kOrbs[i].warm ? pal->gold : pal->rose, oa);
    }

    /* 3. Lightweight rotating Crest of Light rays (static emblem baked in render_static; animate rays when moving) */
    float speed_ratio = clampf(st->smooth_speed / 100.0f, 0.0f, 1.15f);
    if (speed_ratio > 0.06f || boost > 0.08f) {
        float rot_rad = DEG2RAD(now * (4.0f + speed_ratio * 10.0f + boost * 16.0f));
        float ccx = L->hero_cx + far_x * 0.55f;
        float ccy = L->hero_cy - 20.0f * u + far_y * 0.55f;
        uint32_t rc = rgba_c(pal->gold, 0.09f + boost * 0.06f);
        float rl = 148.0f * u;
        for (int i = 0; i < 4; ++i) {
            float a = rot_rad + (float)i * (float)(M_PI * 0.25);
            float dx = cosf(a) * rl, dy = sinf(a) * rl;
            api->draw_line(ctx, ccx - dx, ccy - dy, ccx + dx, ccy + dy, maxf(1.4f, 2.0f * u), rc);
        }
    }
}

/* ---------------- Z-Layer 1 (Back) & Z-Layer 4 (Front): 3D Tilted Data Holy Rings ---------------- */

static void draw_tilted_data_holy_rings(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                        float cx, float cy, float R,
                                        const AngewomonState *st, const MiniDashTelemetry *t,
                                        const AngPalette *pal, float u, int is_front,
                                        float speed_ratio, int has_soc) {
    float soc_ratio = has_soc ? clampf(st->smooth_soc / 100.0f, 0.0f, 1.0f) : 0.0f;
    float boost     = st->boost_mix;
    float regen     = st->regen_mix;
    float tilt_deg  = -11.0f + st->para_x * 8.5f;
    float persp_y   = clampf(0.27f + st->para_y * 0.085f, 0.16f, 0.40f);
    Rgb8  ring_rgb  = (regen > 0.35f) ? pal->regen : pal->gold;

    float a_start = is_front ? 0.0f : 180.0f;
    float a_end   = is_front ? 180.0f : 360.0f;
    float ry      = R * persp_y;

    float outer_w = maxf(3.0f, (is_front ? 5.4f : 3.6f) * u);
    if (!is_front) {
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, R, ry, tilt_deg, a_start, a_end,
                                  maxf(1.8f, 2.4f * u), rgba_c(ring_rgb, 0.22f), 0);
        /* Back dashed rose outer ring + high-speed crimson/rose overflow */
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, R * 1.07f, ry * 1.07f, tilt_deg, 180.0f, 360.0f,
                                  maxf(1.4f, 1.8f * u), rgba_c(pal->rose, 0.32f + boost * 0.32f), 1);
        if (speed_ratio > 0.45f) {
            float bf = clampf((speed_ratio - 0.45f) / 0.55f, 0.0f, 1.0f);
            Rgb8 bc  = (speed_ratio >= 0.82f) ? pal->danger : pal->rose;
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, R, ry, tilt_deg, 360.0f - bf * 180.0f, 360.0f,
                                      outer_w * 0.78f, rgba_c(bc, 0.92f), 0);
        }
    } else {
        float lit_end = (speed_ratio > 0.008f) ? (180.0f - clampf(speed_ratio, 0.0f, 1.0f) * 180.0f) : 180.0f;
        /* Only draw unlit base track segment (zero overdraw under opaque active speed arc) */
        if (lit_end > 0.5f) {
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, R, ry, tilt_deg, 0.0f, lit_end,
                                      maxf(1.8f, 2.4f * u), rgba_c(ring_rgb, 0.34f), 0);
        }
        /* Front active speed energy ring (sweeping 180 deg -> 0 deg left-to-right, opaque for zero joint beads) */
        if (speed_ratio > 0.008f) {
            Rgb8 spd_col = (speed_ratio >= 0.82f) ? pal->danger
                         : ((regen > 0.35f) ? pal->regen : pal->gold);
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, R, ry, tilt_deg, lit_end, 180.0f,
                                      outer_w, rgba_c(spd_col, 1.0f), 0);
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, R, ry, tilt_deg, lit_end, 180.0f,
                                      outer_w * 0.38f, rgba_c(pal->gold_bright, 1.0f), 0);

            /* Glowing diamond energy orb at arc tip */
            float rad = DEG2RAD(lit_end);
            float lx  = cosf(rad) * R;
            float ly  = sinf(rad) * ry;
            float tr  = DEG2RAD(tilt_deg);
            float gx  = cx + lx * cosf(tr) - ly * sinf(tr);
            float gy  = cy + lx * sinf(tr) + ly * cosf(tr);
            fast_radial_glow(ctx, api, gx, gy, 24.0f * u, spd_col, 0.90f);
            api->fill_circle(ctx, gx, gy, 4.5f * u, md_argb(255, 255, 255, 255));
        }

        /* Redline warning zone (0..32 deg) + gold outer trim + 9 scale ticks */
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, R, ry, tilt_deg, 0.0f, 32.0f,
                                  outer_w * 0.65f, md_argb(110, 255, 62, 98), 0);
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, R * 1.07f, ry * 1.07f, tilt_deg, 0.0f, 180.0f,
                                  maxf(1.3f, 1.7f * u), rgba_c(pal->gold, 0.46f + boost * 0.28f), 0);

        float tr = DEG2RAD(tilt_deg);
        float ct = cosf(tr), st_r = sinf(tr);
        for (int k = 1; k <= 9; ++k) {
            float deg = 180.0f - (float)k * 18.0f;
            float a   = DEG2RAD(deg);
            int is_lit = ((float)k * 0.1f) <= speed_ratio + 0.02f;
            float rA = 1.03f;
            float rB = (k % 2 == 0) ? 1.12f : 1.085f;
            float ax = cosf(a) * R * rA, ay = sinf(a) * ry * rA;
            float bx = cosf(a) * R * rB, by = sinf(a) * ry * rB;
            api->draw_line(ctx,
                           cx + ax * ct - ay * st_r, cy + ax * st_r + ay * ct,
                           cx + bx * ct - by * st_r, cy + bx * st_r + by * ct,
                           maxf(1.5f, 2.1f * u),
                           is_lit ? rgba_c(pal->gold, 0.84f) : md_argb(56, 255, 255, 255));
        }
    }

    /* Inner SOC holy ring */
    float in_rx = R * 0.84f;
    float in_ry = ry * 0.84f;
    float in_w  = maxf(2.4f, (is_front ? 3.8f : 2.6f) * u);
    int is_crit = has_soc && t->soc_pct <= 15;
    int is_low  = has_soc && t->soc_pct <= 20;
    Rgb8 soc_c  = is_crit ? pal->danger : (is_low ? pal->warn : pal->regen);
    if (is_front) {
        float soc_end = (soc_ratio > 0.01f) ? (180.0f - soc_ratio * 180.0f) : 180.0f;
        if (soc_end > 0.5f) {
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, in_rx, in_ry, tilt_deg, 0.0f, soc_end,
                                      maxf(1.4f, 1.8f * u), md_argb(30, 255, 255, 255), 0);
        }
        if (soc_ratio > 0.01f) {
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, in_rx, in_ry, tilt_deg,
                                      soc_end, 180.0f, in_w, rgba_c(soc_c, 1.0f), 0);
        }
    } else {
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, in_rx, in_ry, tilt_deg, a_start, a_end,
                                  maxf(1.4f, 1.8f * u), md_argb(30, 255, 255, 255), 0);
        if (soc_ratio > 0.5f) {
            stroke_tilted_ellipse_arc(ctx, api, cx, cy, in_rx, in_ry, tilt_deg,
                                      180.0f, 180.0f + (soc_ratio - 0.5f) * 360.0f,
                                      in_w, rgba_c(soc_c, 0.62f), 0);
        }
    }
}

/* ---------------- Celestial 24-Point Ribbon Power Wave ---------------- */

static void draw_celestial_ribbon_wave(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                       float x0, float x1, float base_y, float amp_max,
                                       const AngewomonState *st, const AngPalette *pal,
                                       float u, int is_front, int has_power, int is_regen,
                                       float speed_ratio) {
    float max_ref = maxf(3000.0f, st->peak_power_w);
    Rgb8 rib_rgb  = is_regen ? pal->regen : (st->boost_mix > 0.4f ? pal->rose : pal->ribbon_a);
    int draw_core = is_front && has_power && (fabsf(st->smooth_power) > 220.0f);
    float px = 0.0f, py = 0.0f;

    for (int idx = 0; idx <= 10; ++idx) {
        int i = (idx == 10) ? (ANG_POWER_HIST_LEN - 1) : ((idx * (ANG_POWER_HIST_LEN - 1)) / 10);
        float t = (float)i / (float)(ANG_POWER_HIST_LEN - 1);
        float x = lerpf(x0, x1, t);
        float val = has_power ? st->power_hist[i] : 0.0f;
        float norm = (val >= 0.0f) ? clampf(val / max_ref, 0.0f, 1.15f)
                                   : -clampf(-val / 1800.0f, 0.0f, 1.0f);
        float env = sinf(t * (float)M_PI);
        float silk = sinf(t * 7.5f - st->now_sec * (2.6f + speed_ratio * 3.8f) +
                          (is_front ? 0.0f : 1.7f)) * (6.0f + fabsf(norm) * 14.0f) * u;
        float lift = -norm * amp_max * (0.45f + 0.55f * env);
        float y = base_y + silk * env + lift + (is_front ? 0.0f : -14.0f * u);
        if (idx > 0) {
            if (is_front) {
                api->draw_line(ctx, px, py, x, y, maxf(2.6f, 3.6f * u), rgba_c(rib_rgb, 0.95f));
                if (draw_core) {
                    api->draw_line(ctx, px, py, x, y, maxf(1.1f, 1.4f * u), rgba_c(pal->gold_bright, 0.92f));
                }
            } else {
                api->draw_line(ctx, px, py, x, y, maxf(1.6f, 2.2f * u), rgba_c(pal->gold, 0.52f));
            }
        }
        px = x;
        py = y;
    }
}

/* ---------------- Z-Layer 1.5: Archangel 6-Wing Surge Back FX ---------------- */

typedef struct {
    float root_x, root_y;
    float arch_x, arch_y;
    float tip_x, tip_y;
    int   feather_count;
    float feather_len;
    float feather_w;
    float base_ang;
    float ang_sweep;
    float flap_spd;
    float flap_amp;
    float phase;
} ArchWingCfg;

static void draw_curved_angel_plume(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                    float x0, float y0, float x1, float y1,
                                    float cx, float cy, float width, float surge,
                                    Rgb8 outer_rgb, Rgb8 mid_rgb, float u) {
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 2.0f) return;
    float nx = -dy / len;
    float ny =  dx / len;

    /* Sculpted 2-triangle layered seraphim plume + bright white-gold rachis spine */
    float mx = 0.25f * x0 + 0.5f * cx + 0.25f * x1;
    float my = 0.25f * y0 + 0.5f * cy + 0.25f * y1;

    uint32_t c_out = rgba_c(outer_rgb, 0.28f * surge);
    api->fill_triangle(ctx, x0, y0, mx + nx * width * 0.84f, my + ny * width * 0.84f, x1, y1, c_out);
    uint32_t c_mid = rgba_c(mid_rgb, 0.46f * surge);
    api->fill_triangle(ctx, x0, y0, x1, y1, mx - nx * width * 0.44f, my - ny * width * 0.44f, c_mid);

    api->draw_line(ctx, x0, y0, x1, y1, maxf(1.0f, 1.45f * u), rgba_c(rgb8(255, 253, 248), 0.76f * surge));
}

static void draw_archangel_light_wing(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      float ox, float oy, float side, float img_sz,
                                      const ArchWingCfg *cfg, float now, float surge,
                                      Rgb8 outer_rgb, Rgb8 mid_rgb, float u) {
    float flap = sinf(now * cfg->flap_spd + cfg->phase) * cfg->flap_amp * surge;
    float open = 0.72f + surge * 0.36f;

    float p0x = ox + side * img_sz * cfg->root_x;
    float p0y = oy + img_sz * cfg->root_y;
    float c1x = ox + side * img_sz * cfg->arch_x * open;
    float c1y = oy + img_sz * (cfg->arch_y - flap * 0.65f) * open;
    float p2x = ox + side * img_sz * cfg->tip_x * open;
    float p2y = oy + img_sz * (cfg->tip_y - flap) * open;

    for (int i = 0; i < cfg->feather_count; ++i) {
        float t  = 0.14f + ((float)i / (float)(cfg->feather_count - 1)) * 0.84f;
        float mt = 1.0f - t;
        float bx = mt * mt * p0x + 2.0f * mt * t * c1x + t * t * p2x;
        float by = mt * mt * p0y + 2.0f * mt * t * c1y + t * t * p2y;
        float wave = sinf(now * 9.5f - (float)i * 0.52f + cfg->phase) * 5.5f * u * surge;
        float flen = img_sz * cfg->feather_len * (0.48f + 0.62f * powf(t, 0.72f)) * open;
        float fang = DEG2RAD(cfg->base_ang + t * cfg->ang_sweep);
        float tx = bx + side * cosf(fang) * flen;
        float ty = by + sinf(fang) * flen + wave;
        float qx = bx + side * cosf(fang - 0.18f) * flen * 0.56f;
        float qy = by + sinf(fang - 0.18f) * flen * 0.56f - 6.0f * u * surge;
        float fw = img_sz * cfg->feather_w * (0.76f + 0.34f * t);

        draw_curved_angel_plume(ctx, api, bx, by, tx, ty, qx, qy, fw, surge, outer_rgb, mid_rgb, u);
    }

    /* Golden arched wing bone (3-segment single-pass bright gold Bezier) */
    float px = p0x, py = p0y;
    for (int k = 1; k <= 3; ++k) {
        float t = (float)k / 3.0f;
        float mt = 1.0f - t;
        float nx = mt * mt * p0x + 2.0f * mt * t * c1x + t * t * p2x;
        float ny = mt * mt * p0y + 2.0f * mt * t * c1y + t * t * p2y;
        api->draw_line(ctx, px, py, nx, ny, maxf(2.0f, 2.8f * u), rgba_c(mid_rgb, 0.90f * surge));
        px = nx; py = ny;
    }

    draw_diamond_sparkle(ctx, api, p2x, p2y, (5.5f + surge * 4.8f) * u, rgb8(255, 248, 224), 0.94f * surge);
}

static void draw_z15_wing_surge_back(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     float cx, float cy, float img_sz,
                                     const AngewomonState *st, const AngPalette *pal, float u) {
    float surge = st->wing_surge;
    if (surge < 0.05f) return;

    float core_y = cy - img_sz * 0.06f;
    Rgb8 lav = rgb8(198, 146, 255);
    float now = st->now_sec;

    /* 1. Multi-layer rose + gold sanctuary glow (LUT-cached) */
    fast_radial_glow(ctx, api, cx, core_y, 96.0f * u, pal->rose, 0.30f * surge);
    fast_radial_glow(ctx, api, cx, core_y, 52.0f * u, pal->gold, 0.34f * surge);

    /* 2. Rotating mandala magic ring + 8 major ticks */
    float halo_r1 = img_sz * (0.33f + surge * 0.11f);
    float rot1 = DEG2RAD(now * (14.0f + surge * 26.0f));
    api->stroke_circle(ctx, cx, core_y, halo_r1, maxf(1.2f, 1.8f * u), rgba_c(pal->gold, 0.40f * surge));
    for (int k = 0; k < 8; ++k) {
        float a = rot1 + ((float)k / 8.0f) * (float)(M_PI * 2.0);
        int is_maj = ((k & 1) == 0);
        float r0 = halo_r1 * (is_maj ? 0.86f : 0.93f);
        float r1 = halo_r1 * (is_maj ? 1.10f : 1.04f);
        api->draw_line(ctx,
                       cx + cosf(a) * r0, core_y + sinf(a) * r0,
                       cx + cosf(a) * r1, core_y + sinf(a) * r1,
                       maxf(1.0f, (is_maj ? 1.8f : 1.1f) * u),
                       rgba_c(is_maj ? pal->gold : pal->rose, (is_maj ? 0.56f : 0.30f) * surge));
    }

    /* 3. Three pairs (6 wings) of S-curved Archangel light wings (4/3/2 plumes per wing) */
    static const ArchWingCfg kUpper = {
        0.11f, -0.06f, 0.38f, -0.50f, 0.66f, -0.34f,
        4, 0.31f, 0.048f, 24.0f, -46.0f, 6.4f, 0.045f, 0.0f
    };
    static const ArchWingCfg kMid = {
        0.12f,  0.00f, 0.42f, -0.14f, 0.65f, -0.04f,
        3, 0.26f, 0.044f, 34.0f, -36.0f, 6.0f, 0.038f, 0.85f
    };
    static const ArchWingCfg kLower = {
        0.12f,  0.07f, 0.38f,  0.08f, 0.58f,  0.25f,
        2, 0.24f, 0.042f, 48.0f, -26.0f, 5.5f, 0.032f, 1.70f
    };
    for (int s_idx = 0; s_idx < 2; ++s_idx) {
        float side = (s_idx == 0) ? 1.0f : -1.0f;
        draw_archangel_light_wing(ctx, api, cx, core_y, side, img_sz, &kLower, now, surge, lav, pal->rose, u);
        draw_archangel_light_wing(ctx, api, cx, core_y, side, img_sz, &kMid,   now, surge, pal->rose, rgb8(255, 206, 232), u);
        draw_archangel_light_wing(ctx, api, cx, core_y, side, img_sz, &kUpper, now, surge, pal->rose, pal->gold, u);
    }

    /* 4. Single pulsing rose/gold sonic boom ring */
    {
        float p = fmodf(st->wing_burst_phase * 0.72f, 1.0f);
        float rx = img_sz * (0.24f + p * 0.56f);
        float ry = rx * 0.50f;
        float a  = sinf(p * (float)M_PI) * (1.0f - p * 0.42f) * 0.40f * surge;
        if (a > 0.04f) {
            stroke_tilted_ellipse_arc(ctx, api, cx, core_y, rx, ry, 0.0f, 0.0f, 360.0f,
                                      maxf(1.4f, (2.6f - p * 1.4f) * u),
                                      rgba_c(pal->rose, a), 0);
        }
    }
}

/* ---------------- Z-Layer 1.8 & Z2 & Z3.4: Typography Interweaving & Giant Battery-Filled Speed ---------------- */

static void draw_z18_interwoven_back_type(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                          const AngLayout *L, const AngewomonState *st,
                                          const AngPalette *pal) {
    float u = L->u;
    float tx = L->hero_cx - st->para_x * 26.0f * u;
    float ty = L->hero_cy - 56.0f * u - st->para_y * 16.0f * u;
    const char *word = (st->boost_mix > 0.38f) ? "C E L E S T I A L"
                     : ((st->regen_mix > 0.35f) ? "R E G E N E R A T E" : "A N G E W O M O N");
    const char *sub  = (st->boost_mix > 0.38f) ? "OVERDRIVE · HOLY ARROW"
                     : ((st->regen_mix > 0.35f) ? "CREST OF LIGHT · ENERGY RECLAIM"
                                                : "CREST OF LIGHT · HOLY SANCTUM");
    api->draw_text(ctx, tx, ty, 44.0f * u, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                   rgba_c(pal->gold, 0.14f + st->wing_surge * 0.10f), word);
    api->draw_text(ctx, tx - st->para_x * 6.0f * u, ty + 34.0f * u, maxf(10.0f, 11.5f * u),
                   MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   rgba_c(pal->gold, 0.32f + st->wing_surge * 0.20f), sub);
}

static void format_speed_str(char *buf, size_t cap, float smooth_speed,
                             int has_speed, int show_leading_zeros) {
    if (!has_speed) {
        snprintf(buf, cap, "--");
        return;
    }
    int spd = (int)roundf_a(maxf(0.0f, smooth_speed));
    if (spd > 999) spd = 999;
    if (show_leading_zeros) {
        snprintf(buf, cap, "%03d", spd);
    } else {
        snprintf(buf, cap, "%d", spd);
    }
}

static void draw_z2_depth_behind_speed(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                       const AngLayout *L, const AngewomonState *st,
                                       const MiniDashTelemetry *t, const AngOptions *opt,
                                       const AngPalette *pal, int has_speed, int has_soc) {
    float u = L->u;
    char spd_str[12];
    format_speed_str(spd_str, sizeof(spd_str), st->smooth_speed, has_speed, opt->show_leading_zeros);

    float sx = L->hero_cx - st->para_x * 22.0f * u;
    float sy = L->speed_y - st->para_y * 14.0f * u;
    float skew = clampf(-st->para_x * 0.055f, -0.08f, 0.08f);

    float glyph_h = L->speed_sz * 0.78f;
    float glyph_w = glyph_h * 0.68f;
    float adv     = glyph_w * 0.94f;

    /* 1. Reactive champagne-gold halo behind speed digits (static base baked in render_static) */
    if (st->boost_mix > 0.12f) {
        fast_radial_glow(ctx, api, sx, sy, 96.0f * u, pal->gold, 0.20f + st->boost_mix * 0.14f);
    }

    /* 2. Monumental SOC Battery-Fill Speed Digits with strict vertical clip-culling! */
    float soc_pct = has_soc ? clampf(st->smooth_soc, 0.0f, 100.0f) : 100.0f;
    Rgb8 fill_rgb = pal->speed_fill;
    if (has_soc && t->soc_pct <= 15)      fill_rgb = pal->danger;
    else if (has_soc && t->soc_pct <= 20) fill_rgb = pal->warn;

    float bot_y   = sy + glyph_h * 0.5f;
    float split_y = bot_y - (soc_pct * 0.01f) * glyph_h;
    int   iy_sp   = (int)roundf_a(split_y);

    if (has_soc && soc_pct > 0.5f && soc_pct < 99.5f && has_ext_api(api) && api->set_clip_rect != NULL) {
        /* Upper un-filled luminous pearl white (culled to [z_stage.y, iy_sp]) */
        MiniDashRect r_up;
        r_up.x = L->z_stage.x;
        r_up.y = L->z_stage.y;
        r_up.w = L->z_stage.w;
        r_up.h = (int16_t)((iy_sp > L->z_stage.y) ? (iy_sp - L->z_stage.y) : 0);
        r_up = rect_intersect(r_up, L->z_stage);
        if (r_up.w > 0 && r_up.h > 0) {
            safe_set_clip(ctx, api, r_up);
            draw_speed_string_fill(ctx, api, spd_str, sx, sy, glyph_w, glyph_h, adv, skew,
                                   (float)r_up.y - 2.0f, (float)(r_up.y + r_up.h) + 2.0f,
                                   md_argb(255, 255, 253, 249));
        }

        /* Lower SOC-filled golden / rose / emerald liquid level (culled to [iy_sp, bot_y]) */
        MiniDashRect r_lo;
        r_lo.x = L->z_stage.x;
        r_lo.y = (int16_t)iy_sp;
        r_lo.w = L->z_stage.w;
        r_lo.h = (int16_t)((L->bot_y > iy_sp) ? (L->bot_y - iy_sp) : 0);
        r_lo = rect_intersect(r_lo, L->z_stage);
        if (r_lo.w > 0 && r_lo.h > 0) {
            safe_set_clip(ctx, api, r_lo);
            draw_speed_string_fill(ctx, api, spd_str, sx, sy, glyph_w, glyph_h, adv, skew,
                                   (float)r_lo.y - 2.0f, (float)(r_lo.y + r_lo.h) + 2.0f,
                                   rgba_c(fill_rgb, 1.0f));
        }

        /* Restore stage clip */
        safe_set_clip(ctx, api, L->z_stage);
    } else {
        uint32_t solid_c = (has_soc && soc_pct >= 99.5f) ? rgba_c(fill_rgb, 1.0f)
                                                         : md_argb(255, 255, 253, 249);
        draw_speed_string_fill(ctx, api, spd_str, sx, sy, glyph_w, glyph_h, adv, skew,
                               (float)L->z_stage.y, (float)L->bot_y, solid_c);
    }

    /* Crisp champagne-gold outline around speed digits */
    draw_speed_string_stroke(ctx, api, spd_str, sx, sy, glyph_w, glyph_h, adv, skew,
                             (float)L->z_stage.y, (float)L->bot_y,
                             rgba_c(pal->gold, 0.62f), maxf(1.2f, 1.5f * u));

    /* 4. Mode + live lean angle crown with Crest of Light emblem */
    const char *mode_zh = (pal->mode_id == ANG_MODE_SPORT) ? "运动"
                        : ((pal->mode_id == ANG_MODE_ECO) ? "经济" : "街道");
    const char *mode_en = (pal->mode_id == ANG_MODE_SPORT) ? "SPORT"
                        : ((pal->mode_id == ANG_MODE_ECO) ? "ECO" : "STREET");
    float lean_deg = ((t->flags & MD_FLAG_LEAN_VALID) != 0u || fabsf(t->lean_deg) >= 0.5f)
                   ? t->lean_deg : 0.0f;
    char title[48];
    if (fabsf(lean_deg) >= 1.5f) {
        snprintf(title, sizeof(title), "%s · %s · %c %d°",
                 mode_zh, mode_en, (lean_deg > 0.0f) ? 'R' : 'L',
                 (int)roundf_a(fabsf(lean_deg)));
    } else {
        snprintf(title, sizeof(title), "%s · %s", mode_zh, mode_en);
    }
    float crown_y = sy - L->speed_sz * 0.48f;
    float crown_fs = maxf(12.0f, 13.5f * u);
    float tw = api->measure_text_w(ctx, crown_fs, MD_FONT_HEAVY, title);
    draw_light_crest(ctx, api, sx - tw * 0.5f - 14.0f * u, crown_y, 6.2f * u,
                     0.0f, pal->gold_bright, 1.0f, 0.42f);
    api->draw_text(ctx, sx + 4.0f * u, crown_y + 0.5f * u, crown_fs,
                   MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, rgba_c(pal->gold_bright, 1.0f), title);
}

static void draw_z34_interwoven_front_wireframe(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                              const AngLayout *L, const AngewomonState *st,
                                              const AngOptions *opt, float hero_top_y,
                                              float hero_mid_y, int has_speed) {
    if (!has_ext_api(api) || api->set_clip_rect == NULL) return;
    float u = L->u;
    char spd_str[12];
    format_speed_str(spd_str, sizeof(spd_str), st->smooth_speed, has_speed, opt->show_leading_zeros);

    float sx = L->hero_cx - st->para_x * 19.0f * u;
    float sy = L->speed_y - st->para_y * 12.0f * u;
    float skew = clampf(-st->para_x * 0.055f, -0.08f, 0.08f);
    float glyph_h = L->speed_sz * 0.78f;
    float glyph_w = glyph_h * 0.68f;
    float adv     = glyph_w * 0.94f;

    MiniDashRect r_ov;
    r_ov.x = (int16_t)roundf_a(L->hero_cx - L->speed_sz * 1.35f);
    r_ov.y = (int16_t)roundf_a(hero_top_y);
    r_ov.w = (int16_t)roundf_a(L->speed_sz * 2.70f);
    r_ov.h = (int16_t)roundf_a(maxf(16.0f * u, hero_mid_y - hero_top_y));
    r_ov = rect_intersect(r_ov, L->z_stage);
    if (r_ov.w > 0 && r_ov.h > 0) {
        safe_set_clip(ctx, api, r_ov);
        draw_speed_string_stroke(ctx, api, spd_str, sx, sy, glyph_w, glyph_h, adv, skew,
                                 (float)r_ov.y - 2.0f, (float)(r_ov.y + r_ov.h) + 2.0f,
                                 rgba_c(rgb8(255, 246, 226), 0.34f + st->wing_surge * 0.16f),
                                 maxf(1.1f, 1.5f * u));
        safe_set_clip(ctx, api, L->z_stage);
    }
}

/* ---------------- Z-Layer 3.5: Foreground Wing Surge, Feathers, Rapid Bow & Myotismon Boss ---------------- */

static const struct { float ox, oy, ang; } kWingAnchors[8] = {
    { -0.34f, -0.24f, -146.0f }, { -0.40f, -0.06f, -168.0f },
    { -0.37f,  0.11f,  168.0f }, { -0.29f,  0.25f,  146.0f },
    {  0.34f, -0.24f,  -34.0f }, {  0.40f, -0.06f,  -12.0f },
    {  0.37f,  0.11f,   12.0f }, {  0.29f,  0.25f,   34.0f }
};

static void update_and_draw_wing_front_fx(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                          float cx, float cy, float img_sz, float dt,
                                          AngewomonState *st, const AngPalette *pal,
                                          float u, float speed_ratio) {
    float surge  = st->wing_surge;
    float core_y = cy - img_sz * 0.06f;
    float now    = st->now_sec;

    /* 1. Update 36-feather physics particle pool */
    for (int i = st->wing_feather_cnt - 1; i >= 0; --i) {
        SacredFeather *f = &st->wing_feathers[i];
        f->age += dt;
        if (f->age >= f->life) {
            st->wing_feathers[i] = st->wing_feathers[--st->wing_feather_cnt];
            continue;
        }
        float drag = expf(-1.05f * dt);
        f->vx *= drag;
        f->vy = f->vy * drag + f->lift * dt;
        f->x += (f->vx + sinf(now * 5.2f + f->seed) * 18.0f * u) * dt;
        f->y += (f->vy + cosf(now * 4.6f + f->seed) * 12.0f * u) * dt;
        f->rot += f->spin * dt;
    }

    float spawn_rate = (surge > 0.12f) ? (16.0f + surge * 50.0f) : ((speed_ratio > 0.25f) ? 1.2f : 0.0f);
    st->feather_spawn_acc += spawn_rate * dt;
    while (st->feather_spawn_acc >= 1.0f && st->wing_feather_cnt < ANG_MAX_FEATHERS) {
        st->feather_spawn_acc -= 1.0f;
        st->feather_seq = (st->feather_seq + 1u) % 997u;
        uint32_t seq = st->feather_seq;
        int ai = (int)(seq % 8u);
        float h1 = (float)((seq * 37u) % 100u) * 0.01f;
        float h2 = (float)((seq * 73u + 19u) % 100u) * 0.01f;
        float h3 = (float)((seq * 53u + 41u) % 100u) * 0.01f;
        float rad = DEG2RAD(kWingAnchors[ai].ang + (h1 - 0.5f) * 38.0f);
        float spd = img_sz * (0.42f + h2 * 0.62f) * (0.55f + surge * 0.95f);
        float sr  = 0.68f + h3 * 0.40f;

        SacredFeather *nf = &st->wing_feathers[st->wing_feather_cnt++];
        nf->x    = cx + kWingAnchors[ai].ox * img_sz * sr;
        nf->y    = core_y + kWingAnchors[ai].oy * img_sz * sr;
        nf->vx   = cosf(rad) * spd + st->bank_norm * 45.0f * u;
        nf->vy   = sinf(rad) * spd - (16.0f + surge * 28.0f) * u;
        nf->lift = (-22.0f + (h1 - 0.5f) * 36.0f) * u;
        nf->rot  = kWingAnchors[ai].ang + (h2 - 0.5f) * 50.0f;
        nf->spin = (h3 - 0.5f) * (160.0f + surge * 210.0f);
        nf->len  = (13.0f + h2 * 18.0f) * u * (0.85f + surge * 0.42f);
        nf->age  = 0.0f;
        nf->life = 0.70f + h1 * 0.72f;
        nf->warm = (uint8_t)((seq & 1u) == 0u);
        nf->seed = (float)seq * 1.7f;
    }

    /* 2. Twin-helix airflow ribbons + 8 wing sparkles + bow-tip lens flare */
    if (surge >= 0.08f) {
        static const struct { float side, y_off, dir_y, phase; } kRibbons[4] = {
            { -1.0f, -0.20f, -0.26f, 0.0f },
            {  1.0f, -0.20f, -0.26f, 1.4f },
            { -1.0f,  0.14f,  0.22f, 2.7f },
            {  1.0f,  0.14f,  0.22f, 4.1f }
        };
        for (int ri = 0; ri < 4; ++ri) {
            float sx = cx + kRibbons[ri].side * img_sz * 0.24f;
            float sy = core_y + kRibbons[ri].y_off * img_sz;
            float span_x = img_sz * (0.34f + surge * 0.26f);

            float px = sx, py = sy;
            Rgb8 rc = (ri & 1) ? pal->gold : pal->rose;
            for (int k = 1; k <= 4; ++k) {
                float t = (float)k * 0.25f;
                float nx = sx + kRibbons[ri].side * span_x * t;
                float arch = sinf(t * (float)M_PI) * (16.0f + surge * 20.0f) * u;
                float helix = sinf(t * 7.8f - now * (9.5f + surge * 6.0f) + kRibbons[ri].phase) *
                              (8.0f + t * 14.0f) * u * surge;
                float ny = sy + kRibbons[ri].dir_y * img_sz * t * 0.68f
                           - arch * (kRibbons[ri].y_off < 0.0f ? 1.0f : -0.6f) + helix;
                api->draw_line(ctx, px, py, nx, ny, maxf(1.6f, 2.4f * u), rgba_c(rc, 0.82f * surge));
                px = nx; py = ny;
            }
        }

        for (int i = 0; i < 8; i += 2) {
            float twk = 0.45f + 0.55f * sinf(now * (7.5f + (float)i * 1.1f) + (float)i * 2.3f);
            float sx = cx + kWingAnchors[i].ox * img_sz * (0.86f + 0.08f * sinf(now * 6.0f + (float)i));
            float sy = core_y + kWingAnchors[i].oy * img_sz * (0.86f + 0.08f * cosf(now * 5.0f + (float)i));
            draw_diamond_sparkle(ctx, api, sx, sy, (4.5f + surge * 5.0f) * u * twk,
                                 ((i & 2) == 0) ? pal->gold : pal->rose, 0.88f * surge * twk);
        }

        if (surge > 0.34f) {
            float fa = clampf((surge - 0.34f) / 0.66f, 0.0f, 1.0f);
            float fx = cx + img_sz * (st->boost_mix > 0.35f ? 0.34f : 0.0f);
            float fy = core_y - img_sz * (st->boost_mix > 0.35f ? 0.09f : 0.16f);
            float fw = img_sz * (0.48f + fa * 0.42f);
            if (st->boost_mix > 0.35f) {
                float rr = (30.0f + fa * 12.0f) * u;
                stroke_tilted_ellipse_arc(ctx, api, fx, fy, rr * 0.36f, rr, 0.0f, 0.0f, 360.0f,
                                          maxf(1.4f, 2.2f * u), rgba_c(pal->gold, 0.65f * fa), 0);
            }
            /* Zero-sqrt horizontal NEON lens flare streak + Crest of Light glint */
            api->draw_line(ctx, fx - fw * 0.46f, fy, fx + fw * 0.46f, fy,
                           maxf(3.2f, 5.0f * u), rgba_c(pal->rose, 0.42f * fa));
            api->draw_line(ctx, fx - fw * 0.36f, fy, fx + fw * 0.36f, fy,
                           maxf(1.4f, 2.2f * u), rgba_c(rgb8(255, 254, 248), 0.88f * fa));
            draw_light_crest(ctx, api, fx, fy, (11.0f + fa * 7.0f) * u, 0.0f,
                             pal->gold_bright, fa, 0.62f);
        }
    }

    /* 3. Draw spinning sacred feathers + golden meteor trails */
    for (int i = 0; i < st->wing_feather_cnt; ++i) {
        const SacredFeather *f = &st->wing_feathers[i];
        float p = f->age / f->life;
        float env = sinf(minf(1.0f, p * 4.0f) * (float)(M_PI * 0.5)) * (1.0f - p);
        float a = clampf(env * (0.46f + surge * 0.54f), 0.0f, 0.98f);
        if (a < 0.03f) continue;
        if (surge > 0.16f) {
            api->draw_line(ctx, f->x - f->vx * 0.055f, f->y - f->vy * 0.055f, f->x, f->y,
                           maxf(1.2f, 2.2f * u),
                           rgba_c(f->warm ? pal->gold : pal->rose, a * 0.54f));
        }
        draw_sacred_feather(ctx, api, f->x, f->y, f->len * (1.0f - p * 0.22f), f->rot,
                            a, f->warm ? pal->gold : pal->rose, pal->gold_bright, u);
    }
}

/* Bow local-to-world transform matching angewomon_arrow.png */
static void bow_local_to_world(float lx, float ly, const ArrowPose *pose, float *ox, float *oy) {
    float px = lx * pose->size * pose->sx;
    float py = ly * pose->size * pose->sy;
    float r  = DEG2RAD(pose->rot_deg);
    float c  = cosf(r), s = sinf(r);
    *ox = pose->cx + px * c - py * s;
    *oy = pose->cy + px * s + py * c;
}

static void spawn_rapid_bow_volley(AngewomonState *st, float ox, float oy,
                                   float base_ang, float frenzy, float u) {
    st->bow_shot_seq = (st->bow_shot_seq + 1u) % 9973u;
    uint32_t seq = st->bow_shot_seq;

    /* 3D elliptical release shockwave ring */
    if (st->bow_ring_cnt >= ANG_MAX_BOW_RINGS) {
        memmove(&st->bow_rings[0], &st->bow_rings[1], sizeof(BowRing) * (ANG_MAX_BOW_RINGS - 1));
        st->bow_ring_cnt = ANG_MAX_BOW_RINGS - 1;
    }
    BowRing *nr = &st->bow_rings[st->bow_ring_cnt++];
    nr->x     = ox;
    nr->y     = oy;
    nr->angle = base_ang;
    nr->age   = 0.0f;
    nr->life  = 0.22f - minf(0.08f, frenzy * 0.06f);
    nr->r0    = (11.0f + frenzy * 7.0f) * u;
    nr->r1    = (44.0f + frenzy * 30.0f) * u;
    nr->frost = (uint8_t)(frenzy > 0.72f && ((seq & 1u) == 0u));

    int count = 1;
    if (frenzy >= 0.78f)      count = (seq % 3u == 0u) ? 5 : 4;
    else if (frenzy >= 0.50f) count = 3;
    else if (frenzy >= 0.26f) count = 2;

    float perp_x = -sinf(base_ang), perp_y = cosf(base_ang);
    float fwd_x  =  cosf(base_ang), fwd_y  = sinf(base_ang);

    for (int i = 0; i < count; ++i) {
        if (st->bow_shot_cnt >= ANG_MAX_BOW_SHOTS) {
            memmove(&st->bow_shots[0], &st->bow_shots[1], sizeof(BowShot) * (ANG_MAX_BOW_SHOTS - 1));
            st->bow_shot_cnt = ANG_MAX_BOW_SHOTS - 1;
        }
        float lane = (count == 1) ? 0.0f : ((float)i - (float)(count - 1) * 0.5f);
        float h1   = (float)((seq * 37u + (uint32_t)i * 53u) % 100u) * 0.01f - 0.5f;
        float h2   = (float)((seq * 71u + (uint32_t)i * 29u) % 100u) * 0.01f;
        float spread = lane * (0.044f + frenzy * 0.022f) + h1 * (0.014f + frenzy * 0.012f);
        float ang  = base_ang + spread;
        int is_main = (fabsf(lane) < 0.26f);
        float spd_px = (560.0f + frenzy * 440.0f + (is_main ? 70.0f : 0.0f) + h2 * 70.0f) * u;
        float lat_off  = lane * (11.0f + frenzy * 5.5f) * u + h1 * 4.0f * u;
        float back_off = fabsf(lane) * (18.0f + frenzy * 8.0f) * u;
        int is_frost = (frenzy > 0.62f && !is_main && (((seq + (uint32_t)i) & 1u) == 0u));

        BowShot *s = &st->bow_shots[st->bow_shot_cnt++];
        s->x        = ox + perp_x * lat_off - fwd_x * back_off;
        s->y        = oy + perp_y * lat_off - fwd_y * back_off;
        s->vx       = cosf(ang) * spd_px;
        s->vy       = sinf(ang) * spd_px;
        s->angle    = ang;
        s->len      = (is_main ? 182.0f : 138.0f) * u + frenzy * (is_main ? 68.0f : 48.0f) * u;
        s->thick    = (is_main ? 5.6f : 3.6f) * u;
        s->head_len = (is_main ? 48.0f : 34.0f) * u;
        s->head_w   = (is_main ? 11.4f : 7.6f) * u;
        s->age      = 0.0f;
        s->life     = 1.05f + h2 * 0.14f;
        s->is_main  = (uint8_t)is_main;
        s->is_frost = (uint8_t)is_frost;
        s->warm     = (uint8_t)(((seq + (uint32_t)i) & 1u) == 0u);
    }
}

static void draw_holy_arrow_projectile(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                       const BowShot *s, const AngPalette *pal, float u, float alpha) {
    if (alpha <= 0.02f) return;
    Rgb8 glow_rgb = s->is_frost ? rgb8(116, 226, 255)
                  : (s->is_main ? pal->rose : (s->warm ? pal->gold : pal->rose));
    Rgb8 acc_rgb  = s->is_frost ? rgb8(210, 248, 255)
                  : (s->is_main ? pal->gold : pal->rose);
    float c = cosf(s->angle), sn = sinf(s->angle);
#define AX(lx, ly) (s->x + (lx) * c - (ly) * sn)
#define AY(lx, ly) (s->y + (lx) * sn + (ly) * c)

    /* 1. Crisp 2-pass glowing lance shaft */
    float tl = s->len;
    api->draw_line(ctx, AX(-tl, 0.0f), AY(-tl, 0.0f), AX(0.0f, 0.0f), AY(0.0f, 0.0f),
                   maxf(2.4f, s->thick * 0.92f), rgba_c(glow_rgb, 0.78f * alpha));
    api->draw_line(ctx, AX(-tl * 0.84f, 0.0f), AY(-tl * 0.84f, 0.0f), AX(s->head_len * 0.55f, 0.0f), AY(s->head_len * 0.55f, 0.0f),
                   maxf(1.4f, s->thick * 0.42f), rgba_c(rgb8(255, 255, 255), 0.98f * alpha));

    /* 2. Single golden diamond band on main sacred arrows */
    if (s->is_main) {
        float off = -s->head_len * 0.36f;
        float rad = s->head_w * 1.25f;
        float rx  = rad * 0.30f;
        uint32_t rc = rgba_c(pal->gold, 0.88f * alpha);
        float rlw = maxf(1.4f, 2.0f * u);
        api->draw_line(ctx, AX(off, -rad), AY(off, -rad), AX(off + rx, 0.0f), AY(off + rx, 0.0f), rlw, rc);
        api->draw_line(ctx, AX(off + rx, 0.0f), AY(off + rx, 0.0f), AX(off, rad), AY(off, rad), rlw, rc);
        api->draw_line(ctx, AX(off, rad), AY(off, rad), AX(off - rx, 0.0f), AY(off - rx, 0.0f), rlw, rc);
        api->draw_line(ctx, AX(off - rx, 0.0f), AY(off - rx, 0.0f), AX(off, -rad), AY(off, -rad), rlw, rc);
    }

    /* 3. Sharp 4:1 diamond lance arrowhead + incandescent core glint */
    float hl = s->head_len, hw = s->head_w;
    if (s->is_main) {
        fast_radial_glow(ctx, api, AX(hl * 0.22f, 0.0f), AY(hl * 0.22f, 0.0f),
                         24.0f * u, glow_rgb, 0.56f * alpha);
    }
    uint32_t c_outer = rgba_c(glow_rgb, 0.94f * alpha);
    api->fill_triangle(ctx, AX(hl * 0.92f, 0.0f), AY(hl * 0.92f, 0.0f),
                       AX(-hl * 0.28f, -hw), AY(-hl * 0.28f, -hw),
                       AX(-hl * 0.06f, 0.0f), AY(-hl * 0.06f, 0.0f), c_outer);
    api->fill_triangle(ctx, AX(hl * 0.92f, 0.0f), AY(hl * 0.92f, 0.0f),
                       AX(-hl * 0.06f, 0.0f), AY(-hl * 0.06f, 0.0f),
                       AX(-hl * 0.28f,  hw), AY(-hl * 0.28f,  hw), c_outer);

    /* 4. Crisp V-wing light fletching */
    float fx = -tl * 0.70f, fw = hw * 0.95f;
    api->draw_line(ctx, AX(fx + 22.0f * u, 0.0f), AY(fx + 22.0f * u, 0.0f),
                   AX(fx - 12.0f * u, -fw), AY(fx - 12.0f * u, -fw),
                   maxf(1.5f, 2.2f * u), rgba_c(acc_rgb, 0.84f * alpha));
    api->draw_line(ctx, AX(fx + 22.0f * u, 0.0f), AY(fx + 22.0f * u, 0.0f),
                   AX(fx - 12.0f * u,  fw), AY(fx - 12.0f * u,  fw),
                   maxf(1.5f, 2.2f * u), rgba_c(acc_rgb, 0.84f * alpha));
#undef AX
#undef AY
}

static void trigger_boss_hit(AngewomonState *st, float hit_x, float hit_y,
                             const BowShot *shot, int has_power, float u) {
    st->crit_seq = (st->crit_seq + 1u) % 9973u;
    uint32_t seq = st->crit_seq;

    st->boss_hit_flash = 1.0f;
    st->boss_knock_x   = minf(18.0f * u, st->boss_knock_x + (shot->is_main ? 10.0f : 6.0f) * u);
    st->boss_shake_phase += 2.3f;
    st->boss_crit_pulse = 1.0f;

    float raw_crit = has_power ? maxf(0.0f, roundf_a(fabsf(st->smooth_power)))
                               : maxf(120.0f, roundf_a(st->smooth_speed * 42.0f));
    int crit_val = (raw_crit > 0.5f) ? (int)raw_crit : (int)maxf(120.0f, roundf_a(st->smooth_speed * 38.0f));
    int is_mega  = (shot->is_main || crit_val >= 2600 || st->bow_frenzy >= 0.68f);

    float dmg = maxf(260.0f, (float)crit_val * (shot->is_main ? 0.52f : 0.28f));
    st->boss_hp -= dmg;
    if (st->boss_hp <= 0.0f) {
        st->boss_ko_count += 1;
        st->boss_respawn_flash = 1.0f;
        st->boss_ko_banner_fx  = 1.0f;
        st->boss_present       = 0;
        st->boss_linger_timer  = 0.0f;
        st->boss_cooldown_timer = 8.0f;
        st->boss_hp = 0.0f;
    }

    if (st->boss_impact_cnt >= ANG_MAX_IMPACTS) {
        memmove(&st->boss_impacts[0], &st->boss_impacts[1], sizeof(BossImpact) * (ANG_MAX_IMPACTS - 1));
        st->boss_impact_cnt = ANG_MAX_IMPACTS - 1;
    }
    BossImpact *im = &st->boss_impacts[st->boss_impact_cnt++];
    im->x     = hit_x;
    im->y     = hit_y;
    im->age   = 0.0f;
    im->life  = 0.24f;
    im->r     = (shot->is_main ? 28.0f : 19.0f) * u;
    im->rot   = (float)((int)((seq * 47u) % 180u) - 90);
    im->frost = shot->is_frost;
    im->mega  = (uint8_t)is_mega;

    float min_gap = (st->bow_frenzy >= 0.6f) ? 0.095f : 0.14f;
    if (shot->is_main || (st->now_sec - st->last_crit_popup_at) >= min_gap) {
        st->last_crit_popup_at = st->now_sec;
        if (st->crit_popup_cnt >= ANG_MAX_CRIT_POPUPS) {
            memmove(&st->crit_popups[0], &st->crit_popups[1], sizeof(CritPopup) * (ANG_MAX_CRIT_POPUPS - 1));
            st->crit_popup_cnt = ANG_MAX_CRIT_POPUPS - 1;
        }
        int lane_idx = (int)(seq % 5u);
        float h1 = (float)((seq * 37u) % 100u) * 0.01f - 0.5f;
        float h2 = (float)((seq * 73u + 17u) % 100u) * 0.01f - 0.5f;
        int disp_val = shot->is_main ? crit_val
                                     : (int)maxf(1.0f, roundf_a((float)crit_val * (0.97f + (h2 + 0.5f) * 0.06f)));
        float slot_x = (float)(lane_idx - 2) * 26.0f * u + h1 * 12.0f * u;
        float slot_y = ((lane_idx % 2 == 0) ? -22.0f : 8.0f) * u + h2 * 14.0f * u;

        CritPopup *cp = &st->crit_popups[st->crit_popup_cnt++];
        cp->x     = hit_x - 18.0f * u + slot_x;
        cp->y     = hit_y + slot_y;
        cp->vx    = (-48.0f + (float)(lane_idx - 2) * 18.0f) * u;
        cp->vy    = (-86.0f - (float)(lane_idx % 3) * 24.0f) * u;
        cp->age   = 0.0f;
        cp->life  = is_mega ? 0.50f : 0.42f;
        cp->mega  = (uint8_t)is_mega;
        cp->frost = shot->is_frost;
        snprintf(cp->text, sizeof(cp->text), "%d!", disp_val);
    }
}

static void draw_dark_boss_enemy(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                 const AngLayout *L, float dt, AngewomonState *st,
                                 const AngPalette *pal) {
    float u = L->u;
    float now = st->now_sec;

    st->boss_hit_flash     = dampf(st->boss_hit_flash,     0.0f, 15.0f, dt);
    st->boss_knock_x       = dampf(st->boss_knock_x,       0.0f, 14.0f, dt);
    st->boss_respawn_flash = dampf(st->boss_respawn_flash, 0.0f,  4.2f, dt);
    st->boss_ko_banner_fx  = dampf(st->boss_ko_banner_fx,  0.0f,  2.4f, dt);
    st->boss_portal_fx     = dampf(st->boss_portal_fx,     0.0f,  3.2f, dt);
    st->boss_crit_pulse    = dampf(st->boss_crit_pulse,    0.0f,  9.0f, dt);

    float appear = smoothstepf(st->boss_appear_mix);
    float ko_fx  = st->boss_ko_banner_fx;
    if (appear <= 0.02f && ko_fx <= 0.03f) return;

    float hit     = st->boss_hit_flash;
    float knock   = st->boss_knock_x;
    float respawn = st->boss_respawn_flash;
    float portal  = st->boss_portal_fx;
    float hover   = sinf(now * 2.8f) * 5.5f * u;
    float shake_y = (hit > 0.04f) ? sinf(now * 88.0f + st->boss_shake_phase) * hit * 7.5f * u : 0.0f;
    float enter_x = (1.0f - appear) * 48.0f * u;
    float enter_s = lerpf(0.68f, 1.0f, appear);
    float cx = L->boss_x + knock + enter_x;
    float cy = L->boss_y + hover + shake_y;
    float r  = L->boss_r;
    float spr_sz = r * 3.15f * enter_s;

    float hp_max = (st->boss_max_hp > 1.0f) ? st->boss_max_hp : 120000.0f;
    float hp_ratio = clampf(st->boss_hp / hp_max, 0.0f, 1.0f);
    st->boss_hp_display = dampf(st->boss_hp_display, hp_ratio, 12.0f, dt);
    st->boss_hp_lag     = dampf(st->boss_hp_lag,     hp_ratio,  3.6f, dt);

    /* 1. Crimson-violet boss aura (LUT-cached) + shadow rift arrival rings + KO burst rings */
    fast_radial_glow(ctx, api, cx, cy, 96.0f * u,
                     (hit > 0.25f) ? pal->rose : rgb8(138, 28, 198),
                     (hit > 0.25f) ? (0.38f * hit * appear) : (0.32f * appear));
    fast_radial_glow(ctx, api, cx, cy, 52.0f * u,
                     (hit > 0.20f) ? rgb8(255, 236, 246) : rgb8(220, 24, 78),
                     (hit > 0.20f) ? (0.42f * hit * appear) : (0.26f * appear));

    if (portal > 0.03f) {
        float pr = r * (0.55f + (1.0f - portal) * 1.85f);
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, pr * 0.56f, pr, 0.0f, 0.0f, 360.0f,
                                  maxf(2.2f, 5.0f * u * portal), rgba_c(rgb8(224, 52, 132), portal * 0.90f), 0);
        stroke_tilted_ellipse_arc(ctx, api, cx, cy, pr * 0.56f * 0.78f, pr * 0.78f, 0.0f, 0.0f, 360.0f,
                                  maxf(1.6f, 3.2f * u * portal), rgba_c(rgb8(168, 86, 255), portal * 0.78f), 0);
    }
    if (respawn > 0.04f) {
        float rr = r * (0.76f + (1.0f - respawn) * 1.65f);
        api->stroke_circle(ctx, cx, cy, rr, maxf(2.0f, 4.5f * u * respawn),
                           rgba_c(rgb8(255, 78, 148), respawn * 0.88f));
        api->stroke_circle(ctx, cx, cy, rr * 0.78f, maxf(1.4f, 2.8f * u * respawn),
                           rgba_c(rgb8(186, 98, 255), respawn * 0.76f));
    }

    /* 2. Myotismon Boss sprite: 100% cached exact-size fast blit once appeared!
     * Hit impact expressed via punchy knockback + vertical shake + bright hit glow + cross-slash */
    float base_bsz = roundf_a(r * 3.15f);
    if (appear > 0.03f) {
        int steady = (appear > 0.80f);
        float bw = steady ? base_bsz : roundf_a(spr_sz);
        float bh = bw;
        uint8_t ba = steady ? 255u : clamp_u8(appear * 255.0f);
        if (!safe_draw_sprite(ctx, api, st->spr_boss, cx, cy, bw, bh, ba, 0.0f)) {
            api->fill_circle(ctx, cx, cy, r * 0.65f, rgba_c(rgb8(96, 20, 128), appear));
            api->stroke_circle(ctx, cx, cy, r * 0.72f, 2.5f * u, rgba_c(rgb8(255, 62, 128), appear));
        }
        if (hit > 0.16f) {
            fast_radial_glow(ctx, api, cx, cy, 52.0f * u, rgb8(255, 224, 240), hit * 0.52f * appear);
        }
    }

    /* 3. Compact HP bar & KO badge neatly offset left of right-wing telemetry */
    if (appear > 0.05f) {
        float bar_w  = maxf(88.0f * u, r * 1.24f);
        float bar_h  = 6.8f * u;
        float bar_cx = cx - 76.0f * u;
        float bar_x  = bar_cx - bar_w * 0.5f;
        float bar_y  = cy - spr_sz * 0.41f;
        api->fill_round_rect(ctx, bar_x - 1.5f * u, bar_y - 1.5f * u,
                             bar_w + 3.0f * u, bar_h + 3.0f * u, 4.0f * u,
                             rgba_c(rgb8(10, 5, 22), 0.90f * appear));
        api->stroke_round_rect(ctx, bar_x - 1.5f * u, bar_y - 1.5f * u,
                               bar_w + 3.0f * u, bar_h + 3.0f * u, 4.0f * u, 1.0f * u,
                               rgba_c(rgb8(255, 76, 140), 0.64f * appear));
        if (st->boss_hp_lag > 0.01f) {
            api->fill_round_rect(ctx, bar_x, bar_y, bar_w * st->boss_hp_lag, bar_h, 3.0f * u,
                                 rgba_c(rgb8(255, 214, 130), 0.84f * appear));
        }
        if (st->boss_hp_display > 0.01f) {
            api->fill_grad_h(ctx, bar_x, bar_y, bar_w * st->boss_hp_display, bar_h, 3.0f * u,
                             rgba_c(rgb8(230, 28, 93), appear),
                             rgba_c(rgb8(184, 75, 255), appear));
        }
        char boss_title[32];
        if (st->boss_ko_count > 0) {
            snprintf(boss_title, sizeof(boss_title), "暗夜魔灵 · KO %d", st->boss_ko_count);
        } else {
            snprintf(boss_title, sizeof(boss_title), "暗夜魔灵 · BOSS");
        }
        api->draw_text(ctx, bar_cx, bar_y - 11.0f * u, maxf(10.5f, 11.5f * u),
                       MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                       (hit > 0.35f) ? rgba_c(rgb8(255, 255, 255), appear)
                                     : rgba_c(rgb8(255, 164, 204), appear),
                       boss_title);
    }

    /* 4. KO golden flash banner */
    if (ko_fx > 0.04f) {
        float ko_scale = 0.85f + (1.0f - ko_fx) * 0.42f;
        float ko_y = cy - r * 0.25f - (1.0f - ko_fx) * 28.0f * u;
        float ko_a = minf(1.0f, ko_fx * 1.4f);
        fast_radial_glow(ctx, api, cx, ko_y, 52.0f * u, rgb8(255, 92, 168), 0.55f * ko_fx);
        api->draw_text(ctx, cx + 2.0f * u, ko_y + 2.0f * u, 36.0f * u * ko_scale,
                       MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, rgba_c(rgb8(24, 6, 32), 0.85f * ko_a), "KO!");
        api->draw_text(ctx, cx, ko_y, 36.0f * u * ko_scale,
                       MD_FONT_HEAVY, MD_ALIGN_CENTER, 1, rgba_c(rgb8(255, 232, 132), ko_a), "KO!");
    }

    /* 5. Cross-slash impact shockwaves */
    for (int i = st->boss_impact_cnt - 1; i >= 0; --i) {
        BossImpact *im = &st->boss_impacts[i];
        im->age += dt;
        if (im->age >= im->life) {
            st->boss_impacts[i] = st->boss_impacts[--st->boss_impact_cnt];
            continue;
        }
        float p = im->age / im->life;
        float ease = 1.0f - powf(1.0f - p, 2.2f);
        float a = (1.0f - p) * 0.95f;
        Rgb8 col = im->frost ? rgb8(136, 232, 255)
                             : (im->mega ? rgb8(255, 206, 96) : pal->rose);
        float rr = im->r * (0.45f + ease * 1.15f);
        float rad = DEG2RAD(im->rot);
        float cs = cosf(rad), sn = sinf(rad);

        fast_radial_glow(ctx, api, im->x, im->y, 24.0f * u, col, 0.58f * a);
        api->draw_line(ctx, im->x - cs * rr * 1.25f, im->y - sn * rr * 1.25f,
                       im->x + cs * rr * 1.25f, im->y + sn * rr * 1.25f,
                       maxf(1.5f, (3.2f - p * 1.8f) * u), rgba_c(rgb8(255, 255, 255), a));
        api->draw_line(ctx, im->x + sn * rr * 0.95f, im->y - cs * rr * 0.95f,
                       im->x - sn * rr * 0.95f, im->y + cs * rr * 0.95f,
                       maxf(1.2f, (2.4f - p * 1.4f) * u), rgba_c(col, a));
    }
}

static void update_and_draw_crit_popups(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                        float dt, AngewomonState *st, float u) {
    for (int i = st->crit_popup_cnt - 1; i >= 0; --i) {
        CritPopup *p = &st->crit_popups[i];
        p->age += dt;
        if (p->age >= p->life) {
            st->crit_popups[i] = st->crit_popups[--st->crit_popup_cnt];
            continue;
        }
        float drag = expf(-3.2f * dt);
        p->vx *= drag;
        p->vy *= drag;
        p->x += p->vx * dt;
        p->y += p->vy * dt;

        float t = p->age / p->life;
        float pop_sc = (t < 0.14f) ? lerpf(0.72f, 1.36f, t / 0.14f)
                                   : ((t < 0.28f) ? lerpf(1.36f, 1.0f, (t - 0.14f) / 0.14f) : 1.0f);
        float a = (t < 0.08f) ? (t / 0.08f)
                              : ((t > 0.62f) ? clampf(1.0f - (t - 0.62f) / 0.38f, 0.0f, 1.0f) : 1.0f);
        if (a <= 0.02f) continue;

        float sz = (p->mega ? 22.0f : 16.0f) * u * pop_sc;
        Rgb8 fill = p->frost ? rgb8(146, 238, 255)
                             : (p->mega ? rgb8(255, 212, 84) : rgb8(255, 118, 178));

        api->draw_text(ctx, p->x + 1.5f * u, p->y + 1.5f * u, sz, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                       rgba_c(rgb8(14, 4, 24), 0.90f * a), p->text);
        api->draw_text(ctx, p->x, p->y, sz, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                       rgba_c(fill, a), p->text);
    }
}

static void update_and_draw_rapid_bow_fx(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                         const ArrowPose *pose, const AngLayout *L, float dt,
                                         AngewomonState *st, const AngPalette *pal,
                                         float draw_tension, int has_power) {
    float u = L->u;
    float now = st->now_sec;
    float bow_mix = st->bow_active_mix;
    float frenzy  = st->bow_frenzy;
    float recoil  = st->bow_recoil;
    float vib     = st->bow_string_vib;
    float world_angle = -0.131f + DEG2RAD(pose->rot_deg);

    /* 1. Dynamic vibrating bowstring + charge beam + hand/muzzle flares */
    if (bow_mix > 0.08f && pose->alpha > 0.08f) {
        float a = bow_mix * pose->alpha;
        float top_lx = 0.085f, top_ly = -0.415f;
        float bot_lx = 0.118f, bot_ly =  0.135f;
        float pull_lerp = clampf(draw_tension * (1.0f + frenzy * 0.24f), 0.0f, 1.24f);
        float shake = sinf(now * (78.0f + frenzy * 52.0f)) * vib * (0.044f + frenzy * 0.022f);
        float mid_lx = lerpf(0.056f, -0.072f, pull_lerp) + shake;
        float mid_ly = lerpf(-0.142f, -0.146f, pull_lerp) + shake * 0.14f;

        float top_x, top_y, bot_x, bot_y, mid_x, mid_y, tip_x, tip_y, grip_x, grip_y;
        bow_local_to_world(top_lx, top_ly, pose, &top_x, &top_y);
        bow_local_to_world(bot_lx, bot_ly, pose, &bot_x, &bot_y);
        bow_local_to_world(mid_lx, mid_ly, pose, &mid_x, &mid_y);
        bow_local_to_world(0.445f, -0.212f, pose, &tip_x, &tip_y);
        bow_local_to_world(0.220f, -0.182f, pose, &grip_x, &grip_y);

        /* High-frenzy ghost double-string */
        if (vib > 0.10f || frenzy > 0.45f) {
            float g_off = (vib > 0.10f) ? (-shake * 1.15f) : ((draw_tension - 0.5f) * 0.045f);
            float gmx, gmy;
            bow_local_to_world(mid_lx + g_off, mid_ly, pose, &gmx, &gmy);
            uint32_t cg = rgba_c(pal->rose, (0.28f + frenzy * 0.26f) * a);
            float lw = maxf(1.8f, 3.0f * u);
            api->draw_line(ctx, top_x, top_y, gmx, gmy, lw, cg);
            api->draw_line(ctx, gmx, gmy, bot_x, bot_y, lw, cg);
        }

        /* Primary glowing bowstring */
        uint32_t c_str_glow = rgba_c(pal->rose, (0.24f + draw_tension * 0.30f + vib * 0.28f) * a);
        uint32_t c_str_gold = rgba_c(pal->gold, (0.64f + draw_tension * 0.30f) * a);
        uint32_t c_str_core = rgba_c(rgb8(255, 254, 248), (0.70f + draw_tension * 0.28f) * a);
        float lw_glow = maxf(2.6f, (3.8f + frenzy * 1.8f) * u);
        api->draw_line(ctx, top_x, top_y, mid_x, mid_y, lw_glow, c_str_glow);
        api->draw_line(ctx, mid_x, mid_y, bot_x, bot_y, lw_glow, c_str_glow);
        api->draw_line(ctx, top_x, top_y, mid_x, mid_y, maxf(1.1f, 1.6f * u), c_str_gold);
        api->draw_line(ctx, mid_x, mid_y, bot_x, bot_y, maxf(1.1f, 1.6f * u), c_str_gold);
        api->draw_line(ctx, top_x, top_y, mid_x, mid_y, maxf(0.7f, 1.0f * u), c_str_core);
        api->draw_line(ctx, mid_x, mid_y, bot_x, bot_y, maxf(0.7f, 1.0f * u), c_str_core);

        /* Glowing arrow shaft charge beam + hand & muzzle diamond flares */
        float charge = clampf(draw_tension * 0.92f + recoil * 0.65f, 0.0f, 1.2f);
        if (charge > 0.08f) {
            float k = minf(1.0f, draw_tension * 1.15f);
            float bsx = lerpf(grip_x, mid_x, k);
            float bsy = lerpf(grip_y, mid_y, k);
            float bex, bey;
            bow_local_to_world(0.445f + recoil * 0.055f, -0.212f - recoil * 0.008f, pose, &bex, &bey);
            api->draw_line(ctx, bsx, bsy, bex, bey, maxf(4.5f, (7.5f + frenzy * 3.5f) * u),
                           rgba_c(pal->rose, 0.34f * charge * a));
            api->draw_line(ctx, bsx, bsy, bex, bey, maxf(1.8f, 2.8f * u),
                           rgba_c(pal->gold, 0.76f * charge * a));
            api->draw_line(ctx, bsx, bsy, bex, bey, maxf(0.9f, 1.3f * u),
                           rgba_c(rgb8(255, 255, 255), 0.94f * charge * a));

            fast_radial_glow(ctx, api, mid_x, mid_y, 24.0f * u, pal->gold, 0.62f * draw_tension * a);
            draw_diamond_sparkle(ctx, api, mid_x, mid_y,
                                 (4.2f + draw_tension * 5.0f + frenzy * 2.5f) * u,
                                 rgb8(255, 250, 232), 0.92f * draw_tension * a);

            float mf = maxf(draw_tension * 0.72f, recoil * 1.15f);
            fast_radial_glow(ctx, api, tip_x, tip_y, 24.0f * u,
                             frenzy > 0.72f ? rgb8(150, 232, 255) : pal->rose, 0.56f * mf * a);
            draw_diamond_sparkle(ctx, api, tip_x, tip_y, (6.5f + mf * 8.5f + frenzy * 3.5f) * u,
                                 rgb8(255, 252, 242), minf(1.0f, mf * a));
        }
    }

    /* 2. Spawn volley on string release crossing (auto-aiming at active Myotismon Boss!) */
    int pending = st->bow_fire_pending;
    st->bow_fire_pending = 0;
    if (pending > 0 && bow_mix > 0.25f && pose->alpha > 0.20f) {
        float mx, my;
        bow_local_to_world(0.365f, -0.200f, pose, &mx, &my);
        if (st->boss_present && st->boss_appear_mix > 0.25f) {
            world_angle = atan2f(L->boss_y - my, L->boss_x - mx);
        }
        for (int k = 0; k < pending; ++k) {
            spawn_rapid_bow_volley(st, mx, my, world_angle, frenzy, u);
        }
    }

    /* 3. Draw Myotismon Boss when active or KO-flashing */
    if (st->boss_appear_mix > 0.02f || st->boss_ko_banner_fx > 0.03f) {
        draw_dark_boss_enemy(ctx, api, L, dt, st, pal);
    }

    /* 4. Update & draw expanding 3D elliptical release sonic rings */
    for (int i = st->bow_ring_cnt - 1; i >= 0; --i) {
        BowRing *r = &st->bow_rings[i];
        r->age += dt;
        if (r->age >= r->life) {
            st->bow_rings[i] = st->bow_rings[--st->bow_ring_cnt];
            continue;
        }
        float p = r->age / r->life;
        float ease = 1.0f - powf(1.0f - p, 2.2f);
        float rad = lerpf(r->r0, r->r1, ease);
        float travel = ease * (32.0f + frenzy * 22.0f) * u;
        float rx = r->x + cosf(r->angle) * travel;
        float ry = r->y + sinf(r->angle) * travel;
        float a  = (1.0f - p) * (0.76f + frenzy * 0.22f);
        Rgb8 col = r->frost ? rgb8(144, 228, 255) : ((i % 2 == 0) ? pal->gold : pal->rose);
        stroke_tilted_ellipse_arc(ctx, api, rx, ry, rad * 0.32f, rad,
                                  r->angle * (float)(180.0 / M_PI), 0.0f, 360.0f,
                                  maxf(1.2f, (2.6f - p * 1.4f) * u), rgba_c(col, a), 0);
    }

    /* 5. Update & draw long glowing Holy / Frost Arrows & boss hit detection */
    float kill_x = L->W + 160.0f * u;
    for (int i = st->bow_shot_cnt - 1; i >= 0; --i) {
        BowShot *s = &st->bow_shots[i];
        s->age += dt;
        s->x += s->vx * dt;
        s->y += s->vy * dt;

        if (st->boss_present && st->boss_appear_mix > 0.25f) {
            float dx = s->x - L->boss_x;
            float dy = s->y - L->boss_y;
            float hit_r = L->boss_r * 1.28f;
            if (dx >= -L->boss_r * 0.55f &&
                (dx * dx + dy * dy <= hit_r * hit_r || s->x >= L->boss_x + L->boss_r * 0.10f)) {
                float hx = minf(s->x, L->boss_x - L->boss_r * 0.10f);
                float hy = clampf(s->y, L->boss_y - L->boss_r * 0.65f, L->boss_y + L->boss_r * 0.65f);
                trigger_boss_hit(st, hx, hy, s, has_power, u);
                st->bow_shots[i] = st->bow_shots[--st->bow_shot_cnt];
                continue;
            }
        }

        if (s->age >= s->life || s->x - s->len > kill_x) {
            st->bow_shots[i] = st->bow_shots[--st->bow_shot_cnt];
            continue;
        }
        float life_env = minf(1.0f, s->age / 0.02f) * (1.0f - powf(s->age / s->life, 3.2f));
        float a = clampf(life_env * 0.98f, 0.0f, 0.98f);
        draw_holy_arrow_projectile(ctx, api, s, pal, u, a);
    }

    /* 6. Floating arcade Crit Damage popups */
    update_and_draw_crit_popups(ctx, api, dt, st, u);
}

/* ---------------- Z-Layer 4: Frameless Orbital Telemetry & Diamond Gear Clasp ---------------- */

static int is_tire_abnormal(int ok, float bar) {
    return ok && (bar < 1.8f || bar > 3.2f);
}

static void draw_light_tether(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                              float x1, float y1, float x2, float y2, Rgb8 col, float u) {
    api->draw_line(ctx, x1, y1, x2, y2, maxf(0.9f, 1.1f * u), rgba_c(col, 0.34f));
    api->fill_circle(ctx, x1, y1, 2.4f * u, rgba_c(col, 1.0f));
    fast_radial_glow(ctx, api, x1, y1, 12.0f * u, col, 0.65f);
}

static void format_duration_zh(char *buf, size_t cap, int32_t sec) {
    if (sec <= 0) {
        snprintf(buf, cap, "00:00");
        return;
    }
    int m = (int)(sec / 60);
    int h = m / 60;
    int rm = m % 60;
    if (h > 0) snprintf(buf, cap, "%d时%02d分", h, rm);
    else       snprintf(buf, cap, "%d分", rm);
}

static void draw_z4_orbital_telemetry(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                      const AngLayout *L, const AngewomonState *st,
                                      const MiniDashTelemetry *t, const AngOptions *opt,
                                      const AngPalette *pal,
                                      int has_soc, int has_power, int is_regen, int is_park) {
    float u = L->u;
    float ox = st->para_x * 10.0f * u;
    float oy = st->para_y * 6.0f * u;
    float pad_x = maxf(18.0f, 24.0f * u);
    float left_x  = pad_x + ox;
    float right_x = L->W - pad_x + ox;
    float upper_y = (float)L->stage_top + L->sky_h * 0.28f + oy;
    float lower_y = (float)L->stage_top + L->sky_h * 0.78f + oy;
    float hcx = L->hero_cx + st->para_x * 22.0f * u;
    float hcy = L->hero_cy + st->para_y * 12.0f * u;

    /* 1. Top-Left Orbital Node: SOC + 10 glowing beads + Range + Voltage */
    int is_crit = has_soc && t->soc_pct <= 15;
    int is_low  = has_soc && t->soc_pct <= 20;
    int is_chg  = (t->flags & MD_FLAG_CHARGING) != 0u;
    Rgb8 soc_c  = is_crit ? pal->danger : (is_low ? pal->warn : pal->regen);

    float arc_rl = maxf(L->ring_r * 1.38f, (hcx - left_x) - 18.0f * u);
    stroke_tilted_ellipse_arc(ctx, api, hcx, hcy, arc_rl, arc_rl, 0.0f, 158.0f, 202.0f,
                              maxf(1.2f, 1.5f * u), rgba_c(soc_c, 0.22f), 0);
    draw_light_tether(ctx, api, left_x + 148.0f * u, upper_y + 26.0f * u,
                      hcx - L->ring_r * 0.72f, hcy + 14.0f * u, soc_c, u);

    api->draw_text(ctx, left_x, upper_y - 24.0f * u, maxf(11.5f, 12.5f * u),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_c(pal->text_muted, 1.0f),
                   is_chg ? "剩余电量 · 光翼充电" : "剩余电量");
    char soc_str[12];
    if (has_soc) snprintf(soc_str, sizeof(soc_str), "%d", (int)roundf_a(st->smooth_soc));
    else         snprintf(soc_str, sizeof(soc_str), "--");
    float soc_fs = maxf(36.0f, 48.0f * u);
    api->draw_text(ctx, left_x, upper_y + 12.0f * u, soc_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                   rgba_c(soc_c, 1.0f), soc_str);
    float soc_w = api->measure_text_w(ctx, soc_fs, MD_FONT_HEAVY, soc_str);
    api->draw_text(ctx, left_x + soc_w + 5.0f * u, upper_y + 20.0f * u, maxf(14.0f, 18.0f * u),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_c(pal->text_secondary, 1.0f), "%");

    int lit_beads = has_soc ? (int)roundf_a(clampf(st->smooth_soc, 0.0f, 100.0f) * 0.1f) : 0;
    for (int i = 0; i < 10; ++i) {
        float bx = left_x + 5.0f * u + (float)i * 14.0f * u;
        float by = upper_y + 46.0f * u;
        api->fill_circle(ctx, bx, by, (i < lit_beads ? 3.5f : 2.2f) * u,
                         (i < lit_beads) ? rgba_c(soc_c, 1.0f) : md_argb(42, 255, 255, 255));
    }

    char rng_str[28], volt_str[28];
    if ((t->flags & MD_FLAG_RANGE_VALID) != 0u || t->range_km > 0.1f) {
        snprintf(rng_str, sizeof(rng_str), "续航 %d km", (int)roundf_a(maxf(0.0f, t->range_km)));
    } else {
        snprintf(rng_str, sizeof(rng_str), "续航 -- km");
    }
    api->draw_text(ctx, left_x, upper_y + 70.0f * u, maxf(16.0f, 20.0f * u),
                   MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, rgba_c(pal->gold_bright, 1.0f), rng_str);
    if (t->batt_voltage_v > 1.0f) {
        snprintf(volt_str, sizeof(volt_str), "电压 %.1f V", t->batt_voltage_v);
    } else {
        snprintf(volt_str, sizeof(volt_str), "电压 -- V");
    }
    api->draw_text(ctx, left_x, upper_y + 94.0f * u, maxf(12.5f, 13.5f * u),
                   MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_c(pal->text_secondary, 1.0f), volt_str);

    /* 2. Top-Right Orbital Node: Crit Power + Peak Crit + Peak Regen + Current / RPM */
    float ru_y = (float)L->stage_top + L->sky_h * 0.21f + oy;
    float cp   = st->boss_crit_pulse;
    Rgb8 pwr_c = is_regen ? pal->regen
                          : ((fabsf(st->smooth_power) >= 3000.0f) ? rgb8(255, 210, 76) : rgb8(255, 98, 168));
    Rgb8 cg_c  = is_regen ? pal->regen : rgb8(255, 78, 128);

    if (!is_regen && cp > 0.05f) {
        fast_radial_glow(ctx, api, right_x - 66.0f * u, ru_y + 12.0f * u, 52.0f * u, cg_c, 0.28f * cp);
    }
    float arc_rr = maxf(L->ring_r * 1.38f, (right_x - hcx) - 18.0f * u);
    stroke_tilted_ellipse_arc(ctx, api, hcx, hcy, arc_rr, arc_rr, 0.0f, 336.0f, 376.0f,
                              maxf(1.2f, 1.5f * u), rgba_c(pwr_c, 0.24f), 0);
    draw_light_tether(ctx, api, right_x - 148.0f * u, ru_y + 24.0f * u,
                      hcx + L->ring_r * 0.72f, hcy + 6.0f * u, pwr_c, u);

    const char *crit_lbl = is_regen ? "能量回充 · REGEN" : "强击输出 · CRIT";
    float cl_fs = maxf(11.5f, 12.5f * u);
    if (!is_regen) {
        float lw = api->measure_text_w(ctx, cl_fs, MD_FONT_BOLD, crit_lbl);
        draw_diamond_sparkle(ctx, api, right_x - lw - 10.0f * u, ru_y - 24.0f * u,
                             (5.0f + cp * 3.2f) * u, rgb8(255, 214, 96), 0.92f);
    }
    api->draw_text(ctx, right_x, ru_y - 24.0f * u, cl_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   is_regen ? rgba_c(pal->regen, 1.0f) : md_argb(255, 255, 184, 216), crit_lbl);

    char pwr_num[20], pwr_unit[8];
    if (has_power) {
        float pw = st->smooth_power;
        if (fabsf(pw) >= 10000.0f) {
            snprintf(pwr_num, sizeof(pwr_num), "%.1f", pw * 0.001f);
            snprintf(pwr_unit, sizeof(pwr_unit), "kW");
        } else {
            snprintf(pwr_num, sizeof(pwr_num), "%d", (int)roundf_a(pw));
            snprintf(pwr_unit, sizeof(pwr_unit), "W");
        }
    } else {
        snprintf(pwr_num, sizeof(pwr_num), "--");
        snprintf(pwr_unit, sizeof(pwr_unit), "W");
    }
    if (!is_regen && (fabsf(st->smooth_power) >= 300.0f || cp > 0.08f)) {
        fast_radial_glow(ctx, api, right_x - 72.0f * u, ru_y + 12.0f * u, 52.0f * u,
                         rgb8(255, 56, 108), 0.16f + cp * 0.22f);
    }
    api->draw_text(ctx, right_x - 28.0f * u, ru_y + 12.0f * u, maxf(34.0f, 46.0f * u),
                   MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1, rgba_c(pwr_c, 1.0f), pwr_num);
    api->draw_text(ctx, right_x, ru_y + 18.0f * u, maxf(13.0f, 16.0f * u),
                   MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->text_secondary, 1.0f), pwr_unit);

    char peak_out[32], peak_reg[32], sub_stat[32];
    if (st->peak_power_w > 1.0f) {
        if (st->peak_power_w >= 10000.0f) snprintf(peak_out, sizeof(peak_out), "峰值强击 %.1f kW", st->peak_power_w * 0.001f);
        else                              snprintf(peak_out, sizeof(peak_out), "峰值强击 %d W", (int)roundf_a(st->peak_power_w));
    } else {
        snprintf(peak_out, sizeof(peak_out), "峰值强击 --");
    }
    if (st->peak_regen_w > 1.0f) {
        snprintf(peak_reg, sizeof(peak_reg), "峰值回充 %d W", (int)roundf_a(st->peak_regen_w));
    } else {
        snprintf(peak_reg, sizeof(peak_reg), "峰值回充 --");
    }
    api->draw_text(ctx, right_x, ru_y + 50.0f * u, maxf(12.5f, 13.5f * u),
                   MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->text_primary, 1.0f), peak_out);
    api->draw_text(ctx, right_x, ru_y + 70.0f * u, maxf(12.0f, 12.5f * u),
                   MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->regen, 1.0f), peak_reg);
    if (fabsf(t->batt_current_a) > 0.1f) {
        snprintf(sub_stat, sizeof(sub_stat), "电流 %.1f A", t->batt_current_a);
        api->draw_text(ctx, right_x, ru_y + 89.0f * u, maxf(11.0f, 12.0f * u),
                       MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->gold, 1.0f), sub_stat);
    } else if (t->max_speed_kmh > 0.5f) {
        snprintf(sub_stat, sizeof(sub_stat), "极速 %d km/h", (int)roundf_a(t->max_speed_kmh));
        api->draw_text(ctx, right_x, ru_y + 89.0f * u, maxf(11.0f, 12.0f * u),
                       MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->gold, 1.0f), sub_stat);
    }

    /* 3. Bottom-Left Node: Dual Tire Pressure */
    int show_tire = (!opt->hide_tpms) && (((t->flags & MD_FLAG_SHOW_TIRE) != 0u) ||
                    ((t->flags & (MD_FLAG_TPMS_F_VALID | MD_FLAG_TPMS_R_VALID)) != 0u));
    if (show_tire) {
        int f_ok  = (t->flags & MD_FLAG_TPMS_F_VALID) != 0u && t->front_bar > 0.05f;
        int r_ok  = (t->flags & MD_FLAG_TPMS_R_VALID) != 0u && t->rear_bar  > 0.05f;
        int f_abn = is_tire_abnormal(f_ok, t->front_bar);
        int r_abn = is_tire_abnormal(r_ok, t->rear_bar);
        int any_a = f_abn || r_abn;

        if (any_a) {
            fast_radial_glow(ctx, api, left_x + 75.0f * u, lower_y + 12.0f * u, 52.0f * u,
                             rgb8(60, 10, 22), 0.72f);
        }
        api->draw_text(ctx, left_x, lower_y - 18.0f * u, maxf(11.0f, 12.0f * u),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                       any_a ? rgba_c(pal->danger, 1.0f) : rgba_c(pal->text_muted, 1.0f),
                       any_a ? "双轮胎压 · 异常" : "双轮胎压 (BAR)");

        char fs_buf[24], rs_buf[24], tmp_buf[64];
        if (f_ok) snprintf(fs_buf, sizeof(fs_buf), "前 %.2f", t->front_bar);
        else      snprintf(fs_buf, sizeof(fs_buf), "前 --");
        if (r_ok) snprintf(rs_buf, sizeof(rs_buf), "后 %.2f", t->rear_bar);
        else      snprintf(rs_buf, sizeof(rs_buf), "后 --");

        float tp_fs = maxf(19.0f, 23.0f * u);
        api->draw_text(ctx, left_x, lower_y + 10.0f * u, tp_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       f_abn ? rgba_c(pal->danger, 1.0f) : rgba_c(pal->text_primary, 1.0f), fs_buf);
        api->draw_text(ctx, left_x + 98.0f * u, lower_y + 10.0f * u, tp_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       r_abn ? rgba_c(pal->danger, 1.0f) : rgba_c(pal->text_primary, 1.0f), rs_buf);

        char ft[16], rt[16];
        if (f_ok && t->front_temp_c > -50) snprintf(ft, sizeof(ft), "%d°C", (int)t->front_temp_c);
        else                               snprintf(ft, sizeof(ft), "--");
        if (r_ok && t->rear_temp_c > -50)  snprintf(rt, sizeof(rt), "%d°C", (int)t->rear_temp_c);
        else                               snprintf(rt, sizeof(rt), "--");
        snprintf(tmp_buf, sizeof(tmp_buf), "前温 %s · 后温 %s", ft, rt);
        api->draw_text(ctx, left_x, lower_y + 34.0f * u, maxf(11.0f, 12.0f * u),
                       MD_FONT_BOLD, MD_ALIGN_LEFT, 1, rgba_c(pal->text_muted, 1.0f), tmp_buf);
    }

    /* 4. Bottom-Right Node: Trip Distance + Duration + Avg Speed (contrast scrim pre-baked in render_static) */
    api->draw_text(ctx, right_x, lower_y - 18.0f * u, maxf(11.0f, 12.0f * u),
                   MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->text_muted, 1.0f), "本次里程 · TRIP");
    char dist_s[24], dur_s[20], avg_s[48];
    snprintf(dist_s, sizeof(dist_s), "%.1f km", maxf(0.0f, t->trip_km));
    api->draw_text(ctx, right_x, lower_y + 10.0f * u, maxf(21.0f, 26.0f * u),
                   MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1, rgba_c(pal->text_primary, 1.0f), dist_s);
    format_duration_zh(dur_s, sizeof(dur_s), t->trip_duration_sec);
    if (t->avg_speed_kmh > 0.1f) {
        snprintf(avg_s, sizeof(avg_s), "时长 %s · 均速 %d", dur_s, (int)roundf_a(t->avg_speed_kmh));
    } else {
        snprintf(avg_s, sizeof(avg_s), "时长 %s · 均速 --", dur_s);
    }
    api->draw_text(ctx, right_x, lower_y + 34.0f * u, maxf(11.5f, 12.5f * u),
                   MD_FONT_BOLD, MD_ALIGN_RIGHT, 1, rgba_c(pal->text_secondary, 1.0f), avg_s);

    /* 5. Central Obsidian Diamond Gear Clasp + km/h + Live Status Tag */
    float clasp_x = L->hero_cx + ox;
    float clasp_y = L->hero_cy + L->ring_r * 0.27f + 22.0f * u + oy;
    const char *gear_ch = (t->gear == 0u) ? "P" : ((t->gear == 2u) ? "R" : "D");
    Rgb8 gear_col = (t->gear == 0u) ? pal->gold_bright
                  : ((t->gear == 2u) ? pal->danger : pal->rose_bright);
    float gr = 17.0f * u;

    char st_text[36];
    st_text[0] = '\0';
    Rgb8 st_col = pal->gold_bright;
    int is_fault  = ((t->flags & (MD_FLAG_FAULT | MD_FLAG_ABS_FAULT)) != 0u);
    int is_cruise = ((t->flags & MD_FLAG_CRUISE) != 0u);

    if (is_fault) {
        snprintf(st_text, sizeof(st_text), "车辆故障");
        st_col = pal->danger;
    } else if (is_regen) {
        snprintf(st_text, sizeof(st_text), "动能回充");
        st_col = pal->regen;
    } else if (is_cruise) {
        snprintf(st_text, sizeof(st_text), "定速巡航");
        st_col = pal->info;
    } else if (is_park) {
        snprintf(st_text, sizeof(st_text), "光境驻车");
        st_col = pal->gold_bright;
    } else if (st->bow_active_mix > 0.50f && st->bow_aps >= 3.5f) {
        snprintf(st_text, sizeof(st_text), "连击 %.1f/s", st->bow_aps);
        st_col = (st->bow_frenzy >= 0.72f) ? rgb8(156, 235, 255) : pal->rose_bright;
    } else if (st->boost_mix > 0.42f) {
        snprintf(st_text, sizeof(st_text), "光翼强击 · BOOST");
        st_col = pal->rose_bright;
    } else if (t->max_speed_kmh > 0.5f) {
        snprintf(st_text, sizeof(st_text), "极速 %d", (int)roundf_a(t->max_speed_kmh));
        st_col = pal->gold_bright;
    }

    float st_fs = maxf(12.0f, 13.5f * u);
    float left_lw  = 54.0f * u;
    float right_lw = st_text[0] ? maxf(76.0f * u, api->measure_text_w(ctx, st_fs, MD_FONT_HEAVY, st_text) + 24.0f * u)
                                : 22.0f * u;
    float pill_x = clasp_x - gr - left_lw;
    float pill_w = gr * 2.0f + left_lw + right_lw;
    float pill_h = 26.0f * u;
    api->fill_round_rect(ctx, pill_x, clasp_y - pill_h * 0.5f, pill_w, pill_h, pill_h * 0.5f,
                         md_argb(206, 8, 5, 20));
    api->stroke_round_rect(ctx, pill_x, clasp_y - pill_h * 0.5f, pill_w, pill_h, pill_h * 0.5f,
                           maxf(1.0f, 1.2f * u), rgba_c(pal->gold, 0.44f));

    /* Diamond gear emblem */
    uint32_t c_dia_bg = md_argb(246, 12, 7, 26);
    api->fill_triangle(ctx, clasp_x, clasp_y - gr, clasp_x + gr, clasp_y, clasp_x, clasp_y + gr, c_dia_bg);
    api->fill_triangle(ctx, clasp_x, clasp_y - gr, clasp_x, clasp_y + gr, clasp_x - gr, clasp_y, c_dia_bg);
    uint32_t c_dia_st = rgba_c(gear_col, 1.0f);
    float dlw = 2.0f * u;
    api->draw_line(ctx, clasp_x, clasp_y - gr, clasp_x + gr, clasp_y, dlw, c_dia_st);
    api->draw_line(ctx, clasp_x + gr, clasp_y, clasp_x, clasp_y + gr, dlw, c_dia_st);
    api->draw_line(ctx, clasp_x, clasp_y + gr, clasp_x - gr, clasp_y, dlw, c_dia_st);
    api->draw_line(ctx, clasp_x - gr, clasp_y, clasp_x, clasp_y - gr, dlw, c_dia_st);

    api->draw_text(ctx, clasp_x, clasp_y + 0.5f * u, 17.5f * u, MD_FONT_HEAVY, MD_ALIGN_CENTER, 1,
                   md_argb(255, 255, 255, 255), gear_ch);
    api->draw_text(ctx, clasp_x - gr - 12.0f * u, clasp_y + 0.5f * u, st_fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   rgba_c(pal->text_primary, 1.0f), "km/h");
    if (st_text[0]) {
        api->draw_text(ctx, clasp_x + gr + 12.0f * u, clasp_y + 0.5f * u, st_fs, MD_FONT_HEAVY, MD_ALIGN_LEFT, 1,
                       rgba_c(st_col, 1.0f), st_text);
    }
}

/* ---------------- Z-Layer 5: Foreground f/1.4 Bokeh & Rising Stardust ---------------- */

static void draw_z5_foreground_bokeh(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                                     const AngLayout *L, const AngewomonState *st,
                                     const AngPalette *pal) {
    float u = L->u;
    float now   = st->now_sec;
    float boost = st->boost_mix;
    float regen = st->regen_mix;
    float fg_x  = st->para_x * 50.0f * u;
    float fg_y  = st->para_y * 28.0f * u;
    Rgb8 glow_c = (regen > 0.35f) ? pal->regen : pal->rose;

    static const struct { float x, spd, r, phase; int warm; } kBokeh[6] = {
        { 0.06f, 0.11f, 22.0f, 0.14f, 0 },
        { 0.93f, 0.10f, 26.0f, 0.52f, 1 },
        { 0.18f, 0.14f, 15.0f, 0.78f, 1 },
        { 0.84f, 0.13f, 18.0f, 0.31f, 0 },
        { 0.32f, 0.12f, 13.0f, 0.63f, 1 },
        { 0.71f, 0.15f, 14.0f, 0.09f, 0 }
    };

    for (int i = 0; i < 6; ++i) {
        float p  = fmodf(now * (kBokeh[i].spd + boost * 0.14f) + kBokeh[i].phase, 1.0f);
        float bx = L->W * kBokeh[i].x + fg_x + sinf(now * 1.1f + (float)i * 2.1f) * 18.0f * u;
        float by = ((regen > 0.38f) ? (L->H * 0.94f - p * L->H * 0.88f)
                                    : (L->H * 0.06f + p * L->H * 0.88f)) + fg_y;
        float br = kBokeh[i].r * u * 1.10f;
        Rgb8 col = kBokeh[i].warm ? pal->gold : glow_c;
        float a  = sinf(p * (float)M_PI) * (0.24f + boost * 0.20f);
        if (a < 0.025f) continue;

        fast_radial_glow(ctx, api, bx, by, br * 1.25f, col, a * 0.78f);
    }

    for (int i = 0; i < 5; ++i) {
        float sp = fmodf(now * (0.18f + (float)(i % 3) * 0.05f + boost * 0.22f) + (float)i * 0.37f, 1.0f);
        float mx = L->W * (0.06f + fmodf((float)i * 0.19f + 0.03f, 0.88f)) + fg_x * 0.82f;
        float my = (L->H * 0.94f - sp * L->H * 0.88f) + fg_y * 0.82f;
        float ma = sinf(sp * (float)M_PI) * (0.42f + boost * 0.38f);
        Rgb8 rgb = (i % 2 == 0) ? pal->gold : glow_c;
        fast_radial_glow(ctx, api, mx, my, 12.0f * u, rgb, ma);
        api->fill_circle(ctx, mx, my, 1.4f * u, rgba_c(rgb8(255, 252, 248), ma * 0.85f));
    }
}

/* ---------------- Top & Bottom Hairline Gold Status Bars ---------------- */

static const char *compass_dir_zh(int deg) {
    static const char *const kDirs[8] = { "北", "东北", "东", "东南", "南", "西南", "西", "西北" };
    int norm = ((deg % 360) + 360) % 360;
    int idx  = ((norm + 22) / 45) % 8;
    return kDirs[idx];
}

static void draw_turn_arrow(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            float cx, float cy, float sz, int dir, uint32_t col) {
    float s = (float)dir;
    api->fill_triangle(ctx,
                       cx + s * sz, cy,
                       cx - s * sz * 0.45f, cy - sz * 0.78f,
                       cx - s * sz * 0.45f, cy + sz * 0.78f,
                       col);
}

static void draw_top_bar(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                         const AngLayout *L, const MiniDashTelemetry *t,
                         const AngPalette *pal, int turn_on) {
    if (L->top_h <= 0) return;
    float u = L->u;
    float fs = maxf(12.0f, 13.5f * u);
    float pad = maxf(14.0f, 18.0f * u);
    float cy  = (float)L->top_h * 0.5f;

    /* Rose-gold hairline bottom divider */
    api->fill_grad_h(ctx, 0.0f, (float)L->top_h - 1.5f, L->W * 0.5f, 1.5f, 0.0f,
                     rgba_c(pal->rose, 0.02f), rgba_c(pal->rose, 0.45f));
    api->fill_grad_h(ctx, L->W * 0.5f, (float)L->top_h - 1.5f, L->W * 0.5f, 1.5f, 0.0f,
                     rgba_c(pal->gold, 0.45f), rgba_c(pal->gold, 0.02f));

    /* Left: Crest of Light + ANGEWOMON + Clock */
    draw_light_crest(ctx, api, pad + 6.0f * u, cy, 6.0f * u, 0.0f, pal->rose_bright, 1.0f, 0.35f);
    api->draw_text(ctx, pad + 18.0f * u, cy + 0.5f * u, maxf(11.0f, fs * 0.85f),
                   MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, rgba_c(pal->rose_bright, 1.0f), "ANGEWOMON");

    char hhmm[12];
    if ((t->flags & MD_FLAG_RTC_VALID) != 0u || t->clock_hour > 0u || t->clock_min > 0u) {
        snprintf(hhmm, sizeof(hhmm), "%02u:%02u", (unsigned)(t->clock_hour % 24u), (unsigned)(t->clock_min % 60u));
    } else {
        snprintf(hhmm, sizeof(hhmm), "--:--");
    }
    api->draw_text(ctx, pad + 112.0f * u, cy + 0.5f * u, fs * 1.10f,
                   MD_FONT_HEAVY, MD_ALIGN_LEFT, 1, rgba_c(pal->text_primary, 1.0f), hhmm);

    /* Center: BLE | GPS | Speed Source + flanking safety telltales & turn arrows */
    float mid_x = L->W * 0.5f;
    int ble_on  = (t->flags & MD_FLAG_BLE_CONNECTED) != 0u;
    int gps_ok  = (t->flags & MD_FLAG_HDG_VALID) != 0u;
    int turn_l  = ((t->flags & MD_FLAG_TURN_LEFT)  != 0u) && turn_on;
    int turn_r  = ((t->flags & MD_FLAG_TURN_RIGHT) != 0u) && turn_on;

    if (turn_l) {
        fast_radial_glow(ctx, api, mid_x - 190.0f * u, cy, 12.0f * u, pal->regen, 0.55f);
        draw_turn_arrow(ctx, api, mid_x - 190.0f * u, cy, 7.5f * u, -1, rgba_c(pal->regen, 1.0f));
    }
    if (turn_r) {
        fast_radial_glow(ctx, api, mid_x + 190.0f * u, cy, 12.0f * u, pal->regen, 0.55f);
        draw_turn_arrow(ctx, api, mid_x + 190.0f * u, cy, 7.5f * u, +1, rgba_c(pal->regen, 1.0f));
    }

    api->draw_text(ctx, mid_x - 104.0f * u, cy, fs * 0.92f, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   ble_on ? rgba_c(pal->regen, 1.0f) : rgba_c(pal->text_muted, 1.0f),
                   ble_on ? "BLE 已连" : "BLE 离线");
    api->draw_text(ctx, mid_x - 46.0f * u, cy, fs * 0.85f, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   rgba_c(pal->gold, 0.28f), "|");
    api->draw_text(ctx, mid_x + 4.0f * u, cy, fs * 0.92f, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   gps_ok ? rgba_c(pal->info, 1.0f) : rgba_c(pal->text_muted, 1.0f),
                   gps_ok ? "GPS 定位" : "GPS 离线");
    api->draw_text(ctx, mid_x + 54.0f * u, cy, fs * 0.85f, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   rgba_c(pal->gold, 0.28f), "|");
    api->draw_text(ctx, mid_x + 108.0f * u, cy, fs * 0.92f, MD_FONT_BOLD, MD_ALIGN_CENTER, 1,
                   rgba_c(pal->text_secondary, 1.0f), "车速:车辆");

    /* Compact active light/safety pills on right-mid if active */
    float badge_x = L->W - pad - 106.0f * u;
    if ((t->flags & MD_FLAG_HIGH_BEAM) != 0u) {
        api->draw_text(ctx, badge_x, cy, fs * 0.88f, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1,
                       rgba_c(pal->info, 1.0f), "远光");
        badge_x -= 40.0f * u;
    } else if ((t->flags & MD_FLAG_LOW_BEAM) != 0u) {
        api->draw_text(ctx, badge_x, cy, fs * 0.88f, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1,
                       rgba_c(pal->regen, 1.0f), "近光");
        badge_x -= 40.0f * u;
    }
    if ((t->flags & MD_FLAG_SIDE_STAND) != 0u) {
        api->draw_text(ctx, badge_x, cy, fs * 0.88f, MD_FONT_HEAVY, MD_ALIGN_RIGHT, 1,
                       rgba_c(pal->warn, 1.0f), "边撑");
    }

    /* Right: Phone battery */
    int p_ok  = (t->flags & MD_FLAG_PHONE_VALID) != 0u;
    int p_chg = (t->flags & MD_FLAG_PHONE_CHG) != 0u;
    char p_str[20];
    if (p_ok) snprintf(p_str, sizeof(p_str), "手机 %u%%", (unsigned)t->phone_batt_pct);
    else      snprintf(p_str, sizeof(p_str), "手机 --%%");
    Rgb8 p_col = (p_ok && t->phone_batt_pct <= 20u) ? pal->danger
               : (p_chg ? pal->regen : pal->text_primary);
    api->draw_text(ctx, L->W - pad, cy, fs * 0.96f, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   rgba_c(p_col, 1.0f), p_str);
}

static void draw_bottom_bar(MiniDashHostCtx *ctx, const MiniDashHostApi *api,
                            const AngLayout *L, const MiniDashTelemetry *t,
                            const AngPalette *pal) {
    if (L->bot_h <= 0) return;
    float u   = L->u;
    float fs  = maxf(11.5f, 13.0f * u);
    float pad = maxf(14.0f, 18.0f * u);
    float cy  = (float)L->bot_y + (float)L->bot_h * 0.52f;
    float usable_w = maxf(120.0f, L->W - pad * 2.0f);
    float slot_w   = usable_w * 0.25f;

    /* Golden hairline top divider */
    api->fill_grad_h(ctx, 0.0f, (float)L->bot_y, L->W * 0.5f, 1.2f, 0.0f,
                     rgba_c(pal->gold, 0.02f), rgba_c(pal->gold, 0.34f));
    api->fill_grad_h(ctx, L->W * 0.5f, (float)L->bot_y, L->W * 0.5f, 1.2f, 0.0f,
                     rgba_c(pal->gold, 0.34f), rgba_c(pal->gold, 0.02f));

    /* 1. Odometer */
    char odo_s[32];
    snprintf(odo_s, sizeof(odo_s), "总里程 %d km", (int)roundf_a(maxf(0.0f, t->odo_km)));
    api->draw_text(ctx, pad, cy, fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   rgba_c(pal->text_secondary, 1.0f), odo_s);

    /* 2. Motor / Battery Temp */
    int mot_ok = (t->motor_temp_c > -80);
    int bat_ok = (t->batt_temp_c > -39.5f);
    int temp_w = (mot_ok && t->motor_temp_c >= 85) || (bat_ok && t->batt_temp_c >= 55.0f);
    char ms[16], bs[16], tb[64];
    if (mot_ok) snprintf(ms, sizeof(ms), "%d°C", (int)t->motor_temp_c); else snprintf(ms, sizeof(ms), "--");
    if (bat_ok) snprintf(bs, sizeof(bs), "%d°C", (int)roundf_a(t->batt_temp_c)); else snprintf(bs, sizeof(bs), "--");
    snprintf(tb, sizeof(tb), "电机 %s / 电池 %s", ms, bs);
    api->draw_text(ctx, pad + slot_w * 1.08f, cy, fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   temp_w ? rgba_c(pal->danger, 1.0f) : rgba_c(pal->text_secondary, 1.0f), tb);

    /* 3. Cell VDiff */
    int vdf_ok = ((t->flags & MD_FLAG_VDIFF_VALID) != 0u) || (t->batt_vdiff_v > 0.0005f);
    char vb[28];
    Rgb8 vc = pal->text_muted;
    if (vdf_ok) {
        int mv = (int)roundf_a((t->batt_vdiff_v > 5.0f) ? t->batt_vdiff_v : (t->batt_vdiff_v * 1000.0f));
        snprintf(vb, sizeof(vb), "压差 Δ%dmV", mv);
        if (mv <= 20)      vc = pal->regen;
        else if (mv <= 45) vc = pal->info;
        else if (mv <= 75) vc = pal->warn;
        else               vc = pal->danger;
    } else {
        snprintf(vb, sizeof(vb), "压差 --");
    }
    api->draw_text(ctx, pad + slot_w * 2.45f, cy, fs, MD_FONT_BOLD, MD_ALIGN_LEFT, 1,
                   rgba_c(vc, 1.0f), vb);

    /* 4. Compass Heading */
    int hdg_ok = (t->flags & MD_FLAG_HDG_VALID) != 0u;
    char hb[32];
    if (hdg_ok) {
        int deg = ((t->heading_deg % 360) + 360) % 360;
        snprintf(hb, sizeof(hb), "航向 %s %d°", compass_dir_zh(deg), deg);
    } else {
        snprintf(hb, sizeof(hb), "航向 --");
    }
    api->draw_text(ctx, L->W - pad, cy, fs, MD_FONT_BOLD, MD_ALIGN_RIGHT, 1,
                   rgba_c(pal->info, 1.0f), hb);
}

/* ---------------- Dirty Rect Helper ---------------- */

static void maybe_restore(const AngewomonState *st, MiniDashHostCtx *ctx,
                          const MiniDashHostApi *api, MiniDashRect r) {
    if (!st->skip_restore && api->restore_static_rect != NULL && r.w > 0 && r.h > 0) {
        api->restore_static_rect(ctx, r.x, r.y, r.w, r.h);
    }
}

static void push_dirty(MiniDashRect *out, int *cnt, int max_dirty, MiniDashRect r) {
    if (out != NULL && *cnt < max_dirty && r.w > 0 && r.h > 0) {
        out[(*cnt)++] = r;
    }
}

/* ---------------- Plugin Lifecycle Callbacks ---------------- */

static int angewomon_init(void *state_ptr, MiniDashHostCtx *ctx, const MiniDashHostApi *api) {
    if (!state_ptr || !validate_host_api(api)) return -1;
    AngewomonState *st = (AngewomonState *)state_ptr;
    memset(st, 0, sizeof(*st));
    st->inited      = 1;
    st->need_full   = 1;
    st->spr_hero    = -1;
    st->spr_arrow   = -1;
    st->spr_boss    = -1;
    st->bow_phase   = 0.28f;
    st->boss_max_hp = 120000.0f;
    st->boss_hp     = 120000.0f;
    st->boss_hp_display = 1.0f;
    st->boss_hp_lag     = 1.0f;
    resolve_sprites(st, ctx, api);
    return 0;
}

static void angewomon_render_static(void *state_ptr, MiniDashHostCtx *ctx,
                                    const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    AngewomonState *st = (AngewomonState *)state_ptr;
    resolve_sprites(st, ctx, api);

    AngOptions opt;
    parse_options(t, &opt);
    AngLayout L;
    compute_layout(t, &opt, &L);

    /* Deep Digimon Crest of Light midnight-violet celestial vertical backdrop */
    api->clear_grad_v3(ctx,
                       md_argb(255, 8, 6, 24),
                       md_argb(255, 21, 13, 48),
                       md_argb(255, 4, 3, 13));

    /* Pre-bake sanctuary radial backlight, evolution holy light pillars & orbital scrims into static_fb */
    float u = L.u;
    api->draw_radial_glow(ctx, L.hero_cx, L.hero_cy - 18.0f * u, 390.0f * u, md_argb(54, 255, 114, 182));
    api->draw_radial_glow(ctx, L.hero_cx, L.hero_cy - 40.0f * u, 240.0f * u, md_argb(44, 245, 202, 120));

    static const float kCols[5] = { 0.14f, 0.28f, 0.50f, 0.72f, 0.86f };
    for (int i = 0; i < 5; ++i) {
        float px = L.W * kCols[i];
        float pw = (30.0f + (float)(i % 3) * 20.0f) * u;
        uint32_t col = (i % 2 == 0) ? md_argb(14, 255, 114, 182) : md_argb(14, 245, 202, 120);
        safe_elliptical_glow(ctx, api, px, (float)L.stage_top + L.sky_h * 0.5f,
                             pw * 0.85f, L.sky_h * 0.55f, 0.0f, col);
    }

    /* Pre-bake subtle Crest of Light emblem + all 4 orbital contrast scrims into static_fb */
    draw_light_crest(ctx, api, L.hero_cx, L.hero_cy - 20.0f * u, 148.0f * u,
                     0.0f, rgb8(245, 202, 120), 0.08f, 0.0f);

    float pad_x = maxf(18.0f, 24.0f * u);
    float upper_y = (float)L.stage_top + L.sky_h * 0.28f;
    float ru_y    = (float)L.stage_top + L.sky_h * 0.21f;
    float lower_y = (float)L.stage_top + L.sky_h * 0.78f;
    api->draw_radial_glow(ctx, pad_x + 75.0f * u, upper_y + 12.0f * u, 110.0f * u, md_argb(148, 8, 5, 20));
    api->draw_radial_glow(ctx, L.W - pad_x - 75.0f * u, ru_y + 12.0f * u, 110.0f * u, md_argb(148, 8, 5, 20));
    api->draw_radial_glow(ctx, pad_x + 75.0f * u, lower_y + 12.0f * u, 92.0f * u, md_argb(148, 8, 5, 20));
    api->draw_radial_glow(ctx, L.W - pad_x - 68.0f * u, lower_y + 12.0f * u, 96.0f * u, md_argb(148, 8, 4, 20));

    /* Subtle dark header/footer backing so top/bottom bars are crisp at rest */
    if (L.top_h > 0) {
        api->fill_round_rect(ctx, 0.0f, 0.0f, L.W, (float)L.top_h, 0.0f, md_argb(120, 6, 4, 16));
    }
    if (L.bot_h > 0) {
        api->fill_round_rect(ctx, 0.0f, (float)L.bot_y, L.W, (float)L.bot_h, 0.0f, md_argb(145, 5, 3, 14));
    }

    st->cached_w  = (int)L.W;
    st->cached_h  = (int)L.H;
    st->need_full = 1;
}

static int angewomon_render_dynamic(void *state_ptr, MiniDashHostCtx *ctx,
                                    const MiniDashHostApi *api, const MiniDashTelemetry *t,
                                    MiniDashRect *dirty_out, int max_dirty) {
    if (!state_ptr || !t || !validate_host_api(api)) return 0;
    AngewomonState *st = (AngewomonState *)state_ptr;
    resolve_sprites(st, ctx, api);

    AngOptions opt;
    parse_options(t, &opt);
    AngLayout L;
    compute_layout(t, &opt, &L);

    /* Time step */
    float dt = 0.016f;
    if (t->dt_ms > 0u) {
        dt = clampf((float)t->dt_ms * 0.001f, 0.001f, 0.08f);
    } else if (st->has_first_sample && t->now_ms >= st->last_now_ms) {
        uint32_t dms = t->now_ms - st->last_now_ms;
        dt = (dms > 0u) ? clampf((float)dms * 0.001f, 0.001f, 0.08f) : 0.001f;
    }
    st->last_now_ms = t->now_ms;
    st->now_sec = (float)t->now_ms * 0.001f;

    /* Telemetry extraction */
    int has_speed = 1;
    float raw_speed = maxf(0.0f, t->speed_kmh);
    float scale_max = maxf(40.0f, (t->scale_max_kmh > 10.0f) ? t->scale_max_kmh : 100.0f);
    int has_soc   = ((t->flags & MD_FLAG_SOC_VALID) != 0u) || (t->soc_pct > 0);
    float raw_soc = has_soc ? clampf((float)t->soc_pct, 0.0f, 100.0f) : 0.0f;
    int has_power = ((t->flags & MD_FLAG_POWER_VALID) != 0u) || (t->power_w != 0) || (t->peak_power_w != 0);
    float raw_power = has_power ? (float)t->power_w : 0.0f;

    if (has_power) {
        if (raw_power > st->peak_power_w) st->peak_power_w = raw_power;
        if ((float)t->peak_power_w > st->peak_power_w) st->peak_power_w = (float)t->peak_power_w;
        if (-raw_power > st->peak_regen_w) st->peak_regen_w = -raw_power;
    }

    int is_regen = has_power && (raw_power < -15.0f);
    int is_park  = (t->gear == 0u && raw_speed < 0.8f);

    if (!st->has_first_sample) {
        st->has_first_sample = 1;
        st->smooth_speed   = raw_speed;
        st->smooth_power   = raw_power;
        st->prev_raw_power = raw_power;
        st->smooth_soc     = raw_soc;
    }

    float next_spd   = dampf(st->smooth_speed, raw_speed, 11.0f, dt);
    float accel_kmhs = (next_spd - st->smooth_speed) / maxf(0.016f, dt);
    float long_g     = clampf(accel_kmhs / 35.0f, -1.0f, 1.0f);
    int strong_pos   = has_power && (raw_power > 1200.0f);
    int is_braking   = !is_park && !strong_pos && (long_g < -0.22f || accel_kmhs < -8.0f);
    int is_boost_now = !is_regen && !is_park && !is_braking && (raw_speed >= 65.0f || raw_power >= 3200.0f);

    float pwr_delta = (raw_power - st->prev_raw_power) / maxf(0.016f, dt);
    st->prev_raw_power = raw_power;
    float accel_imp = 0.0f;
    if (!is_regen && !is_park && !is_braking) {
        accel_imp = maxf(accel_imp, clampf((accel_kmhs - 6.0f) / 14.0f, 0.0f, 1.0f));
        accel_imp = maxf(accel_imp, clampf((long_g - 0.30f) / 0.30f, 0.0f, 1.0f));
        accel_imp = maxf(accel_imp, clampf((pwr_delta - 2200.0f) / 5200.0f, 0.0f, 0.85f));
        if (has_power) accel_imp = maxf(accel_imp, clampf((raw_power - 2400.0f) / 2400.0f, 0.0f, 1.0f));
        if (is_boost_now) accel_imp = maxf(accel_imp, 0.94f);
    }

    st->smooth_speed = next_spd;
    st->smooth_power = dampf(st->smooth_power, raw_power, 10.0f, dt);
    st->smooth_soc   = has_soc ? dampf(st->smooth_soc, raw_soc, 8.0f, dt) : 0.0f;
    st->boost_mix    = dampf(st->boost_mix, is_boost_now ? 1.0f : 0.0f, 5.5f, dt);

    /* Rapid bow state machine (18+ km/h or 2200+ W) */
    int is_rapid_bow = !opt.hide_bow && !is_regen && !is_park && !is_braking &&
                       (raw_speed >= 18.0f || raw_power >= 2200.0f);
    st->bow_active_mix = dampf(st->bow_active_mix, is_rapid_bow ? 1.0f : 0.0f,
                               is_rapid_bow ? 9.5f : 5.0f, dt);
    float spd_fz = clampf((st->smooth_speed - 18.0f) / 82.0f, 0.0f, 1.25f);
    float pwr_fz = has_power ? clampf((st->smooth_power - 2200.0f) / 3800.0f, 0.0f, 0.25f) : 0.0f;
    float tgt_fz = is_rapid_bow ? clampf(spd_fz + pwr_fz * 0.40f, 0.0f, 1.25f) : 0.0f;
    st->bow_frenzy = dampf(st->bow_frenzy, tgt_fz, 7.5f, dt);

    float bow_aps = is_rapid_bow
        ? (1.35f + powf(maxf(0.0f, st->bow_frenzy), 1.38f) * 9.8f)
        : ((st->bow_active_mix > 0.05f) ? 1.2f : 0.0f);
    st->bow_aps = bow_aps;

    const float kBowReleaseP = 0.72f;
    float prev_p = st->bow_phase;
    float next_p = prev_p + bow_aps * dt;
    int fired = 0;
    if (st->bow_active_mix > 0.30f && bow_aps > 0.1f) {
        float cp = prev_p;
        while (fired < 2) {
            float fl = floorf(cp);
            float frac = cp - fl;
            float next_rel = fl + ((frac < kBowReleaseP) ? kBowReleaseP : (1.0f + kBowReleaseP));
            if (next_rel <= next_p) {
                fired += 1;
                cp = next_rel + 0.0001f;
            } else {
                break;
            }
        }
    }
    st->bow_phase = fmodf(next_p, 1.0f);
    st->bow_fire_pending = fired;
    if (fired > 0) {
        st->bow_recoil     = 1.0f;
        st->bow_string_vib = 1.0f;
    } else {
        st->bow_recoil     = dampf(st->bow_recoil,     0.0f, 18.0f + st->bow_frenzy * 14.0f, dt);
        st->bow_string_vib = dampf(st->bow_string_vib, 0.0f, 12.0f + st->bow_frenzy * 8.0f,  dt);
    }

    float draw_tension = 0.0f;
    if (st->bow_active_mix > 0.05f) {
        if (st->bow_phase < kBowReleaseP) {
            draw_tension = powf(st->bow_phase / kBowReleaseP, 1.35f);
        } else {
            draw_tension = maxf(0.0f, 1.0f - ((st->bow_phase - kBowReleaseP) / (1.0f - kBowReleaseP)) * 3.2f);
        }
    }

    /* Myotismon Boss encounter state machine */
    st->boss_cooldown_timer = maxf(0.0f, st->boss_cooldown_timer - dt);
    int trigger_boss = !opt.hide_bow && !is_regen && !is_park && !is_braking &&
                       (raw_speed >= 36.0f || raw_power >= 2600.0f);
    if (st->boss_present) {
        if (is_rapid_bow) {
            st->boss_linger_timer = 3.0f;
        } else {
            st->boss_linger_timer = maxf(0.0f, st->boss_linger_timer - dt);
            if (st->boss_linger_timer <= 0.0f) {
                st->boss_present = 0;
                st->boss_cooldown_timer = maxf(st->boss_cooldown_timer, 4.0f);
            }
        }
    } else if (trigger_boss && st->boss_cooldown_timer <= 0.0f) {
        st->boss_present = 1;
        st->boss_linger_timer = 3.0f;
        float next_hp = minf(240000.0f, 120000.0f + (float)st->boss_ko_count * 20000.0f);
        st->boss_max_hp     = next_hp;
        st->boss_hp         = next_hp;
        st->boss_hp_display = 1.0f;
        st->boss_hp_lag     = 1.0f;
        st->boss_portal_fx  = 1.0f;
    }
    st->boss_appear_mix = dampf(st->boss_appear_mix, st->boss_present ? 1.0f : 0.0f,
                                st->boss_present ? 7.2f : 5.2f, dt);

    /* Wing surge, brake, regen & spring parallax */
    float surge_l = (accel_imp > st->wing_surge) ? 10.0f : 4.2f;
    st->wing_surge = dampf(st->wing_surge, accel_imp, surge_l, dt);
    st->wing_burst_phase = fmodf(st->wing_burst_phase + dt * (0.85f + st->wing_surge * 2.2f), 1000.0f);
    st->brake_mix = dampf(st->brake_mix, is_braking ? 1.0f : 0.0f, 10.0f, dt);
    st->regen_mix = dampf(st->regen_mix, is_regen ? clampf(fabsf(raw_power) / 700.0f, 0.35f, 1.0f) : 0.0f, 6.5f, dt);

    float eff_roll = ((t->flags & MD_FLAG_LEAN_VALID) != 0u || fabsf(t->lean_deg) >= 0.5f)
                   ? t->lean_deg : 0.0f;
    step_spring(&st->bank_norm, &st->bank_vel, clampf(eff_roll / 28.0f, -1.0f, 1.0f), 76.0f, 10.5f, dt);
    step_spring(&st->para_x,    &st->para_vx,  clampf(eff_roll / 26.0f, -1.15f, 1.15f), 82.0f, 11.0f, dt);
    step_spring(&st->para_y,    &st->para_vy,  clampf(long_g * 0.68f,   -1.10f, 1.10f), 76.0f, 11.0f, dt);

    /* 24-pt power ribbon history */
    st->hist_timer += dt;
    if (!st->power_hist_inited) {
        st->power_hist_inited = 1;
        for (int i = 0; i < ANG_POWER_HIST_LEN; ++i) st->power_hist[i] = has_power ? raw_power : 0.0f;
    } else if (st->hist_timer >= 0.10f) {
        st->hist_timer = 0.0f;
        memmove(&st->power_hist[0], &st->power_hist[1], sizeof(float) * (ANG_POWER_HIST_LEN - 1));
        st->power_hist[ANG_POWER_HIST_LEN - 1] = has_power ? st->smooth_power : 0.0f;
    }

    int mode_id = resolve_mode(t, &opt);
    AngPalette pal;
    build_palette(mode_id, t, st->boost_mix > 0.35f, &pal);

    float speed_ratio = clampf(st->smooth_speed / scale_max, 0.0f, 1.15f);
    float power_ratio = has_power ? clampf(fabsf(st->smooth_power) / 5000.0f, 0.0f, 1.1f) : 0.0f;

    int force = st->need_full || ((t->flags & MD_FLAG_FORCE_REDRAW) != 0u) ||
                ((int)L.W != st->cached_w) || ((int)L.H != st->cached_h);
    int dirty_count = 0;

    /* ---------------- Zone 0: Top Status Bar ---------------- */
    int turn_on = (((t->now_ms / 400u) & 1u) == 0u);
    uint32_t k_top = 2166136261u;
    k_top = fnv1a_u32(k_top, (uint32_t)mode_id);
    k_top = fnv1a_u32(k_top, (uint32_t)(t->clock_hour << 8) | t->clock_min);
    k_top = fnv1a_u32(k_top, (uint32_t)t->phone_batt_pct);
    k_top = fnv1a_u32(k_top, t->flags & (MD_FLAG_BLE_CONNECTED | MD_FLAG_HDG_VALID | MD_FLAG_RTC_VALID |
                                         MD_FLAG_PHONE_VALID | MD_FLAG_PHONE_CHG | MD_FLAG_HIGH_BEAM |
                                         MD_FLAG_LOW_BEAM | MD_FLAG_SIDE_STAND | MD_FLAG_TURN_LEFT | MD_FLAG_TURN_RIGHT));
    if ((t->flags & (MD_FLAG_TURN_LEFT | MD_FLAG_TURN_RIGHT)) != 0u) {
        k_top = fnv1a_u32(k_top, (uint32_t)turn_on);
    }

    if (L.top_h > 0 && (force || k_top != st->key_top)) {
        maybe_restore(st, ctx, api, L.z_top);
        safe_set_clip(ctx, api, L.z_top);
        draw_top_bar(ctx, api, &L, t, &pal, turn_on);
        safe_reset_clip(ctx, api);
        st->key_top = k_top;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_top);
    }

    /* ---------------- Zone 1: Main 8-Layer Depth Effect Stage ---------------- */
    uint32_t anim_tick = t->now_ms;

    uint32_t k_stage = 2166136261u;
    k_stage = fnv1a_u32(k_stage, anim_tick);
    k_stage = fnv1a_u32(k_stage, (uint32_t)roundf_a(st->smooth_speed * 10.0f));
    k_stage = fnv1a_u32(k_stage, (uint32_t)t->soc_pct);
    k_stage = fnv1a_u32(k_stage, (uint32_t)(t->power_w + 100000));
    k_stage = fnv1a_u32(k_stage, (uint32_t)roundf_a(t->trip_km * 10.0f));
    k_stage = fnv1a_u32(k_stage, (uint32_t)roundf_a(t->range_km));
    k_stage = fnv1a_u32(k_stage, (uint32_t)t->gear);
    k_stage = fnv1a_u32(k_stage, (uint32_t)mode_id);
    k_stage = fnv1a_u32(k_stage, t->flags);

    if (force || k_stage != st->key_stage) {
        float u = L.u;
        maybe_restore(st, ctx, api, L.z_stage);
        safe_set_clip(ctx, api, L.z_stage);

        /* [Z0] Far Depth Backdrop */
        draw_z0_far_backdrop(ctx, api, &L, st, &pal, power_ratio);

        /* [Z1] Back Half of 3D Tilted Data Holy Rings + Back Celestial Ribbon Power Wave */
        float ring_bx = L.hero_cx - st->para_x * 14.0f * u;
        float ring_by = L.hero_cy + L.ring_r * 0.13f - st->para_y * 10.0f * u;
        if (!opt.hide_rings) {
            draw_tilted_data_holy_rings(ctx, api, ring_bx, ring_by, L.ring_r,
                                        st, t, &pal, u, 0, speed_ratio, has_soc);
        }
        float wave_l = maxf(168.0f * u, L.hero_cx - L.ring_r * 1.48f);
        float wave_r = minf(L.W - 168.0f * u, L.hero_cx + L.ring_r * 1.48f);
        float wave_y = (float)L.stage_top + L.sky_h * 0.635f + st->para_y * 8.0f * u;
        draw_celestial_ribbon_wave(ctx, api, wave_l, wave_r, wave_y, 36.0f * u,
                                   st, &pal, u, 0, has_power, is_regen, speed_ratio);

        /* [Z1.5] Archangel 6-Wing Surge Back FX */
        float hover_y    = sinf(st->now_sec * (2.0f + speed_ratio * 1.4f)) * (5.0f + st->boost_mix * 2.5f) * u;
        float hero_sx    = st->para_x * 20.0f * u;
        float hero_sy    = st->para_y * 12.0f * u;
        float bank_rot   = (fabsf(st->para_x) >= 0.06f || st->brake_mix > 0.15f)
                         ? (st->para_x * 5.8f + st->brake_mix * -2.2f) : 0.0f;
        float base_img   = roundf_a(minf(L.W * 0.465f, L.sky_h * 0.86f));
        float img_sz     = base_img;

        draw_z15_wing_surge_back(ctx, api,
                                 L.hero_cx - st->para_x * 12.0f * u,
                                 L.hero_cy + hover_y - st->para_y * 8.0f * u,
                                 img_sz, st, &pal, u);

        /* [Z1.8] Interwoven Background Typography */
        draw_z18_interwoven_back_type(ctx, api, &L, st, &pal);

        /* [Z2] Monumental 230px SOC Battery-Filled Speed Digits + Mode/Lean Crown */
        draw_z2_depth_behind_speed(ctx, api, &L, st, t, &opt, &pal, has_speed, has_soc);

        /* [Z3] Angewomon Dual-Pose Sprite (fast cached blit when steady, full affine when banking/fading) */
        float hcx = L.hero_cx + hero_sx;
        float hcy = L.hero_cy + hover_y + hero_sy;
        int flat_persp = (fabsf(st->para_x) < 0.05f && fabsf(st->para_y) < 0.05f);
        float persp_sx = flat_persp ? 1.0f : (1.0f - fabsf(st->para_x) * 0.032f);
        float persp_sy = flat_persp ? 1.0f : (1.0f - fabsf(st->para_y) * 0.024f);

        float boost_am = smoothstepf((st->boost_mix - 0.12f) / 0.72f);
        float arrow_mix = maxf(boost_am, smoothstepf(st->bow_active_mix));

        /* Reactive rim halo behind Angewomon (base sanctuary glow pre-baked in render_static) */
        if (st->wing_surge > 0.12f || st->regen_mix > 0.25f) {
            Rgb8 rim_c = (st->regen_mix > 0.35f) ? pal.regen : pal.rose;
            fast_radial_glow(ctx, api, hcx, hcy - img_sz * 0.05f, 96.0f * u,
                             rim_c, 0.24f + st->wing_surge * 0.22f);
        }

        if (arrow_mix < 0.95f) {
            uint8_t ha = (arrow_mix <= 0.05f) ? 255u : clamp_u8((1.0f - arrow_mix * 0.95f) * 255.0f);
            safe_draw_sprite(ctx, api, st->spr_hero, hcx, hcy,
                             roundf_a(img_sz * persp_sx), roundf_a(img_sz * persp_sy),
                             ha, bank_rot);
        }

        float bow_amp = st->bow_active_mix * (0.52f + minf(1.15f, st->bow_frenzy) * 0.78f);
        float jitter_x = (st->bow_frenzy > 0.55f)
            ? sinf(st->now_sec * (42.0f + st->bow_frenzy * 26.0f)) * (st->bow_frenzy - 0.55f) * 4.5f * u * st->bow_active_mix
            : 0.0f;
        float runway_x = (st->bow_active_mix > 0.05f)
            ? (-st->bow_active_mix * (6.0f + minf(1.0f, st->bow_frenzy) * 14.0f) * u) : 0.0f;
        float bow_ox = runway_x + (-draw_tension * 6.0f + st->bow_recoil * 7.6f) * u * bow_amp + jitter_x;
        float bow_oy = (-draw_tension * 2.2f + st->bow_recoil * 3.2f) * u * bow_amp;

        float arrow_base_sz = roundf_a(img_sz * 1.05f);
        ArrowPose ap;
        ap.cx      = hcx + bow_ox;
        ap.cy      = hcy - 4.0f * u + bow_oy;
        ap.size    = arrow_base_sz;
        ap.sx      = persp_sx;
        ap.sy      = persp_sy;
        ap.rot_deg = bank_rot;
        ap.alpha   = (arrow_mix >= 0.95f) ? 1.0f : arrow_mix;

        if (arrow_mix > 0.05f) {
            /* 100% cached exact-size fast blit for Angewomon arrow sprite (zero bilinear ghost copy!) */
            safe_draw_sprite(ctx, api, st->spr_arrow, ap.cx, ap.cy,
                             roundf_a(ap.size * ap.sx), roundf_a(ap.size * ap.sy),
                             (arrow_mix >= 0.95f) ? 255u : clamp_u8(arrow_mix * 255.0f),
                             ap.rot_deg);
            if (st->bow_active_mix > 0.45f && st->bow_frenzy > 0.65f) {
                float fa = clampf((st->bow_frenzy - 0.55f) * 0.85f, 0.0f, 0.65f);
                api->draw_line(ctx, ap.cx - 120.0f * u, ap.cy - 42.0f * u, ap.cx - 32.0f * u, ap.cy - 42.0f * u,
                               maxf(1.4f, 2.0f * u), rgba_c(pal.rose, fa * 0.65f));
                api->draw_line(ctx, ap.cx - 140.0f * u, ap.cy + 14.0f * u, ap.cx - 46.0f * u, ap.cy + 14.0f * u,
                               maxf(1.2f, 1.8f * u), rgba_c(pal.gold, fa * 0.58f));
            }
        }

        /* [Z3.2] Reactive Light-Wrap + compact bottom mist band */
        if (st->wing_surge > 0.12f) {
            fast_radial_glow(ctx, api, hcx, hcy - img_sz * 0.24f, 52.0f * u,
                             pal.gold, 0.16f + st->wing_surge * 0.16f);
        }
        if (power_ratio > 0.18f || st->regen_mix > 0.25f) {
            fast_radial_glow(ctx, api, hcx, hcy + L.ring_r * 0.16f, 52.0f * u,
                             (st->regen_mix > 0.35f) ? pal.regen : pal.gold, 0.16f + power_ratio * 0.12f);
        }

        float mist_h = maxf(34.0f * u, L.sky_h * 0.09f);
        float mist_w = img_sz * 0.68f;
        safe_fill_grad_v(ctx, api, hcx - mist_w * 0.5f, (float)L.bot_y - mist_h, mist_w, mist_h, 0.0f,
                         md_argb(0, 6, 4, 15), rgba_c(pal.sky_bot, 0.94f));

        /* [Z3.4] Typography Interweaving foreground wireframe over helmet & upper wings */
        draw_z34_interwoven_front_wireframe(ctx, api, &L, st, &opt,
                                            hcy - img_sz * 0.46f, hcy - img_sz * 0.06f, has_speed);

        /* [Z3.5] Foreground wing surge FX, 36 feathers, rapid bow, Myotismon Boss & crit popups */
        update_and_draw_wing_front_fx(ctx, api, hcx, hcy, img_sz, dt, st, &pal, u, speed_ratio);
        update_and_draw_rapid_bow_fx(ctx, api, &ap, &L, dt, st, &pal, draw_tension, has_power);

        /* [Z4] Front 3D Tilted Data Holy Rings + Front Ribbon Wave + Orbital Telemetry */
        float ring_fx = L.hero_cx + st->para_x * 22.0f * u;
        float ring_fy = L.hero_cy + L.ring_r * 0.13f + st->para_y * 12.0f * u;
        if (!opt.hide_rings) {
            draw_tilted_data_holy_rings(ctx, api, ring_fx, ring_fy, L.ring_r,
                                        st, t, &pal, u, 1, speed_ratio, has_soc);
        }
        draw_celestial_ribbon_wave(ctx, api, wave_l, wave_r, wave_y, 40.0f * u,
                                   st, &pal, u, 1, has_power, is_regen, speed_ratio);
        draw_z4_orbital_telemetry(ctx, api, &L, st, t, &opt, &pal,
                                  has_soc, has_power, is_regen, is_park);

        /* [Z5] Foreground f/1.4 optical bokeh & rising stardust */
        if (!opt.hide_bokeh) {
            draw_z5_foreground_bokeh(ctx, api, &L, st, &pal);
        }

        safe_reset_clip(ctx, api);
        st->key_stage = k_stage;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_stage);
    }

    /* ---------------- Zone 2: Bottom Status Bar ---------------- */
    int odo_i  = (int)roundf_a(maxf(0.0f, t->odo_km));
    int mot_i  = (t->motor_temp_c > -80) ? (int)t->motor_temp_c : -999;
    int bat_i  = (t->batt_temp_c > -39.5f) ? (int)roundf_a(t->batt_temp_c) : -999;
    int vdf_mv = (((t->flags & MD_FLAG_VDIFF_VALID) != 0u) || (t->batt_vdiff_v > 0.0005f))
               ? (int)roundf_a((t->batt_vdiff_v > 5.0f) ? t->batt_vdiff_v : (t->batt_vdiff_v * 1000.0f)) : -1;
    int hdg_d  = ((t->flags & MD_FLAG_HDG_VALID) != 0u) ? (((t->heading_deg % 360) + 360) % 360) : -1;

    uint32_t k_bot = 2166136261u;
    k_bot = fnv1a_u32(k_bot, (uint32_t)mode_id);
    k_bot = fnv1a_u32(k_bot, (uint32_t)odo_i);
    k_bot = fnv1a_u32(k_bot, (uint32_t)(((mot_i + 300) << 16) ^ (bat_i + 300)));
    k_bot = fnv1a_u32(k_bot, (uint32_t)(((vdf_mv + 5) << 16) ^ (hdg_d + 5)));

    if (L.bot_h > 0 && (force || k_bot != st->key_bot)) {
        maybe_restore(st, ctx, api, L.z_bot);
        safe_set_clip(ctx, api, L.z_bot);
        draw_bottom_bar(ctx, api, &L, t, &pal);
        safe_reset_clip(ctx, api);
        st->key_bot = k_bot;
        push_dirty(dirty_out, &dirty_count, max_dirty, L.z_bot);
    }

    st->need_full = 0;
    return dirty_count;
}

static void angewomon_render_full(void *state_ptr, MiniDashHostCtx *ctx,
                                  const MiniDashHostApi *api, const MiniDashTelemetry *t) {
    if (!state_ptr || !t || !validate_host_api(api)) return;
    AngewomonState *st = (AngewomonState *)state_ptr;
    angewomon_render_static(st, ctx, api, t);
    st->skip_restore = 1;
    angewomon_render_dynamic(st, ctx, api, t, NULL, 0);
    st->skip_restore = 0;
}

static const MiniDashThemePlugin kAngewomonPlugin = {
    MINIDASH_PLUGIN_ABI_VERSION,
    "angewomon",
    "天女兽 · 光明景深圣域",
    (uint32_t)sizeof(AngewomonState),
    angewomon_init,
    angewomon_render_static,
    angewomon_render_dynamic,
    angewomon_render_full
};

MINIDASH_PLUGIN_EXPORT const MiniDashThemePlugin *minidash_theme_entry(uint32_t host_abi_ver) {
    if (host_abi_ver != MINIDASH_PLUGIN_ABI_VERSION) {
        return NULL;
    }
    return &kAngewomonPlugin;
}
