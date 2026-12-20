"""成员 A：生成可复现的二维场景。只在仿真器、模板制作和评估中使用。"""

from __future__ import annotations

from copy import deepcopy
from dataclasses import asdict, dataclass
from numbers import Integral

import numpy as np
from PIL import Image, ImageDraw


OBJECT_KINDS = ("cup", "bottle", "book")
# 所有类别共用同一颜色库，避免仅靠颜色就能知道类别。
PALETTE = ((63, 132, 169), (178, 84, 76), (78, 139, 109),
           (157, 112, 172), (201, 146, 60), (82, 102, 133))


def require_integer(value: object, name: str, minimum: int = 0) -> int:
    """拒绝小数、负数及 True/False，防止坐标、种子被悄悄转换。"""
    if isinstance(value, bool) or not isinstance(value, Integral):
        raise ValueError(f"{name} must be an integer >= {minimum}")
    value = int(value)
    if value < minimum:
        raise ValueError(f"{name} must be an integer >= {minimum}")
    return value


@dataclass(frozen=True)
class SceneConfig:
    """grid_size 按 (行数, 列数)；每格 cell_size × cell_size 像素。"""

    grid_size: tuple[int, int] = (6, 6)
    cell_size: int = 60
    distractor_count: int = 8
    target_kind: str = "cup"

    def __post_init__(self) -> None:
        if not isinstance(self.grid_size, (tuple, list)) or len(self.grid_size) != 2:
            raise ValueError("grid_size must contain (rows, columns)")
        rows, cols = (require_integer(x, "grid dimension", 1) for x in self.grid_size)
        object.__setattr__(self, "grid_size", (rows, cols))
        object.__setattr__(self, "cell_size", require_integer(self.cell_size, "cell_size", 24))
        object.__setattr__(self, "distractor_count", require_integer(self.distractor_count, "distractor_count"))
        if self.distractor_count >= rows * cols:
            raise ValueError("distractor_count must be smaller than number of cells")
        if self.target_kind not in OBJECT_KINDS:
            raise ValueError(f"target_kind must be one of {OBJECT_KINDS}")


@dataclass
class Scene:
    """包含真值的场景数据；不要把这个对象交给搜索策略。"""

    image: Image.Image
    seed: int
    config: SceneConfig
    objects: list[dict]
    background: tuple[int, int, int]

    def evaluation_data(self) -> dict:
        target = next(obj for obj in self.objects if obj["is_target"])
        return {
            "schema_version": 1,
            "scene_seed": self.seed,
            "coordinate_order": "row,column; zero-based",
            "image_size_wh": list(self.image.size),
            "scene_config": asdict(self.config),
            "background_rgb": list(self.background),
            "target_position": list(target["position"]),
            "objects": deepcopy(self.objects),
        }


def render_object(kind: str, color: tuple[int, int, int]) -> Image.Image:
    """画一个透明背景的 96×96 图案。B 可用本函数独立制作模板。"""
    if kind not in OBJECT_KINDS:
        raise ValueError(f"Unknown object kind: {kind}")
    icon = Image.new("RGBA", (96, 96), (0, 0, 0, 0))
    draw = ImageDraw.Draw(icon)
    outline = (39, 48, 60, 255)
    fill = (*color, 255)
    light = tuple(min(255, int(c * 0.65 + 255 * 0.35)) for c in color) + (255,)
    if kind == "cup":
        # 先画右边的杯把，再画杯身；杯把内孔保持透明。
        draw.ellipse((56, 28, 88, 68), fill=fill, outline=outline, width=3)
        draw.ellipse((65, 36, 80, 59), fill=(0, 0, 0, 0))
        draw.rounded_rectangle((16, 24, 66, 80), radius=9,
                               fill=fill, outline=outline, width=3)
        draw.ellipse((16, 19, 66, 34), fill=light, outline=outline, width=3)
        draw.ellipse((23, 24, 59, 29), fill=outline)
    elif kind == "bottle":
        draw.rounded_rectangle((24, 32, 72, 88), radius=11,
                               fill=fill, outline=outline, width=3)
        draw.polygon(((25, 39), (37, 22), (59, 22), (71, 39)), fill=fill)
        draw.rectangle((37, 13, 59, 33), fill=fill, outline=outline, width=3)
        draw.rounded_rectangle((34, 8, 62, 19), radius=3, fill=outline)
        draw.rectangle((29, 51, 67, 70), fill=light)
    else:
        draw.rounded_rectangle((14, 17, 83, 81), radius=4,
                               fill=fill, outline=outline, width=3)
        draw.rectangle((21, 72, 79, 78), fill=(241, 235, 218, 255))
        draw.line((24, 20, 24, 69), fill=outline, width=3)
        draw.line((34, 35, 68, 35), fill=light, width=4)
        draw.line((34, 46, 60, 46), fill=light, width=3)
    return icon


def generate_scene(seed: int = 42, config: SceneConfig | None = None) -> Scene:
    """每个场景恰好一个目标，目标格在全部格子中均匀随机选择。"""
    seed = require_integer(seed, "seed")
    config = config or SceneConfig()
    rng = np.random.Generator(np.random.PCG64(seed))
    rows, cols = config.grid_size
    side = config.cell_size
    base_background = np.array((229, 222, 207))
    background = tuple(int(v) for v in base_background + rng.integers(-5, 6, 3))
    image = Image.new("RGB", (cols * side, rows * side), background)
    # 无放回抽样：物体不重叠；第一个被抽到的格子放目标。
    cells = rng.choice(rows * cols, size=config.distractor_count + 1, replace=False)
    distractor_kinds = [kind for kind in OBJECT_KINDS if kind != config.target_kind]
    objects = []
    for index, flat_cell in enumerate(cells):
        row, col = divmod(int(flat_cell), cols)
        is_target = index == 0
        kind = config.target_kind if is_target else str(rng.choice(distractor_kinds))
        color = PALETTE[int(rng.integers(len(PALETTE)))]
        angle = int(rng.integers(-12, 13))
        icon = render_object(kind, color).rotate(angle, Image.Resampling.BICUBIC,
                                                expand=True)
        visible_box = icon.getbbox()
        if visible_box is not None:
            icon = icon.crop(visible_box)
        # 各类别使用相同缩放规则，保留轮廓的长宽比例。
        longest_side = int(rng.uniform(0.65, 0.84) * side)
        ratio = longest_side / max(icon.size)
        width = max(1, round(icon.width * ratio))
        height = max(1, round(icon.height * ratio))
        icon = icon.resize((width, height), Image.Resampling.LANCZOS)
        margin = max(2, side // 15)
        offset_x = int(rng.integers(margin, side - width - margin + 1))
        offset_y = int(rng.integers(margin, side - height - margin + 1))
        left, top = col * side + offset_x, row * side + offset_y
        image.paste(icon, (left, top), icon)
        objects.append({
            "kind": kind,
            "position": [row, col],
            "bbox_xyxy": [left, top, left + width, top + height],
            "color_rgb": list(color),
            "angle_degrees": angle,
            "is_target": is_target,
        })
    return Scene(image, seed, config, objects, background)
