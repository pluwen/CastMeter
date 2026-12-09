#!/usr/bin/env python3
"""生成 CastMeter 应用图标资产。

输出（仓库 assets/ 目录）：
  icon.png       1024×1024 macOS 主图
  icon.ico       Windows 多尺寸图标（16/24/32/48/64/128/256，Windows 构建用）
  AppIcon.icns   macOS bundle 图标（由 iconset 经 iconutil 生成）

设计：深色圆角底 + L（蓝）/ R（紫）电平条 + 琥珀色目标线，与界面主题一致。
"""

import math
import os
import subprocess
import sys

from PIL import Image, ImageDraw

S = 4  # 超采样倍数
SIZE = 1024
BIG = SIZE * S

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets")


def lerp(a, b, t):
    return tuple(int(round(a + (b - a) * t)) for a, b in zip(a, b))


def rounded_gradient_rect(image, box, radius, top_color, bottom_color):
    """垂直渐变的圆角矩形：按扫描线画渐变，再用抗锯齿圆角模板做透明遮罩。"""
    x0, y0, x1, y1 = [int(v) for v in box]
    width, height = x1 - x0, y1 - y0
    grad = Image.new("RGBA", (width, height))
    grad_draw = ImageDraw.Draw(grad)
    for y in range(height):
        t = y / max(1, height - 1)
        grad_draw.line([(0, y), (width, y)], fill=lerp(top_color, bottom_color, t))
    mask = Image.new("L", (width, height), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, width - 1, height - 1],
                                           radius=radius, fill=255)
    grad.putalpha(mask)
    image.alpha_composite(grad, (x0, y0))


def main():
    img = Image.new("RGBA", (BIG, BIG), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    # 背景：深色圆角方块 + 垂直渐变（macOS 大圆角比例 ~22%）
    radius = int(BIG * 0.22)
    rounded_gradient_rect(img, (0, 0, BIG, BIG), radius,
                          (26, 29, 38, 255), (14, 16, 23, 255))

    # 极细高光描边
    draw.rounded_rectangle([2 * S, 2 * S, BIG - 2 * S, BIG - 2 * S],
                           radius=radius - 2 * S, outline=(70, 78, 96, 140), width=2 * S)

    # L/R 电平条：底部对齐，L 蓝色渐变、R 紫色渐变
    bar_w = 150 * S
    bar_bottom = int(BIG * 0.80)
    bar_l_top = int(BIG * 0.44)
    bar_r_top = int(BIG * 0.54)
    l_x0 = int(BIG * 0.325)
    r_x0 = l_x0 + bar_w + 56 * S

    rounded_gradient_rect(img, (l_x0, bar_l_top, l_x0 + bar_w, bar_bottom),
                          bar_w // 2, (90, 168, 255, 255), (47, 127, 214, 255))
    rounded_gradient_rect(img, (r_x0, bar_r_top, r_x0 + bar_w, bar_bottom),
                          bar_w // 2, (192, 132, 252, 255), (155, 89, 201, 255))

    # 条形高光：顶部一条亮边
    for x0, top in [(l_x0, bar_l_top), (r_x0, bar_r_top)]:
        draw.rounded_rectangle([x0 + 6 * S, top + 6 * S, x0 + bar_w - 6 * S, top + 26 * S],
                               radius=10 * S, fill=(255, 255, 255, 60))

    # 琥珀色目标线（贯穿，圆头）
    line_y = int(BIG * 0.66)
    line_half = 20 * S
    line_x0, line_x1 = int(BIG * 0.24), int(BIG * 0.76)
    draw.rounded_rectangle([line_x0, line_y - line_half, line_x1, line_y + line_half],
                           radius=line_half, fill=(255, 200, 87, 255))

    img = img.resize((SIZE, SIZE), Image.LANCZOS)
    os.makedirs(OUT_DIR, exist_ok=True)
    png_path = os.path.join(OUT_DIR, "icon.png")
    img.save(png_path)

    # Windows 多尺寸 ICO（Windows 构建使用）
    sizes = [16, 24, 32, 48, 64, 128, 256]
    img.save(os.path.join(OUT_DIR, "icon.ico"), sizes=[(s, s) for s in sizes])

    # macOS iconset → icns
    iconset = os.path.join(OUT_DIR, "AppIcon.iconset")
    os.makedirs(iconset, exist_ok=True)
    variants = [(16, "icon_16x16"), (32, "icon_16x16@2x"), (32, "icon_32x32"),
                (64, "icon_32x32@2x"), (128, "icon_128x128"), (256, "icon_128x128@2x"),
                (256, "icon_256x256"), (512, "icon_256x256@2x"), (512, "icon_512x512"),
                (1024, "icon_512x512@2x")]
    for size, name in variants:
        img.resize((size, size), Image.LANCZOS).save(os.path.join(iconset, f"{name}.png"))

    icns_path = os.path.join(OUT_DIR, "AppIcon.icns")
    subprocess.run(["iconutil", "-c", "icns", iconset, "-o", icns_path], check=True)
    print("图标资产已生成:", png_path, icns_path)


if __name__ == "__main__":
    sys.exit(main())
