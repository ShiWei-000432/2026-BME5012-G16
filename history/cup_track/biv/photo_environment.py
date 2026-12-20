"""读取本地照片，提供与合成场景相同格式的局部观察。没有目标真值。"""

from __future__ import annotations

from hashlib import blake2b
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps

from scene_generator import require_integer
from vision_simulator import ObservationInterface, VisionConfig, degrade_patch


class PhotoVisionEnvironment:
    """支持 JPG/PNG 等 Pillow 可读取的图片；先 reset()，再 observe()。

    保持照片原始比例；选中区域等比例缩放、留白适配为 60×60，
    再调用与合成场景相同的模糊、16×16、调暗和噪声处理。
    """

    def __init__(self, image_path: str | Path, *, grid_size: tuple[int, int] = (6, 6),
                 noise_seed: int = 17, vision_config: VisionConfig | None = None) -> None:
        if not isinstance(grid_size, (tuple, list)) or len(grid_size) != 2:
            raise ValueError("grid_size must be (rows, columns)")
        self.grid_size = tuple(require_integer(x, "grid dimension", 1) for x in grid_size)
        self.image_path = Path(image_path)
        self.noise_seed = require_integer(noise_seed, "noise_seed")
        self.vision_config = vision_config or VisionConfig()
        self._image = None
        self._image_seed = None
        self._visits = np.zeros(self.grid_size, dtype=np.int64)

    def reset(self) -> None:
        with Image.open(self.image_path) as source:
            # 按手机照片的方向信息纠正旋转；透明 PNG 放到浅色背景上。
            image = ImageOps.exif_transpose(source).convert("RGBA")
            background = Image.new("RGBA", image.size, (235, 235, 235, 255))
            image = Image.alpha_composite(background, image).convert("RGB")
        rows, cols = self.grid_size
        if image.width < cols or image.height < rows:
            raise ValueError("Photo is too small for this grid; use a larger photo or grid_size=(1,1)")
        self._image = image
        self._image_seed = int.from_bytes(blake2b(image.tobytes(), digest_size=8).digest(), "little")
        self._visits.fill(0)

    def _require_image(self) -> None:
        if self._image is None:
            raise RuntimeError("Call reset() before observing")

    def region_box(self, position: tuple[int, int]) -> tuple[int, int, int, int]:
        self._require_image()
        if not isinstance(position, (tuple, list)) or len(position) != 2:
            raise ValueError("position must be (row, column)")
        row, col = (require_integer(x, "position index") for x in position)
        rows, cols = self.grid_size
        if row >= rows or col >= cols:
            raise ValueError("position is outside the grid")
        width, height = self._image.size
        # 整数边界覆盖整张照片，尺寸无法整除时也不会丢失最右/最下像素。
        return (col * width // cols, row * height // rows,
                (col + 1) * width // cols, (row + 1) * height // rows)

    def region_image(self, position: tuple[int, int]) -> Image.Image:
        """仅用于人工查看/演示，搜索策略拿 observation_interface()。"""
        box = self.region_box(position)
        return self._image.crop(box)

    def preview_image(self) -> Image.Image:
        """完整照片副本，仅用于人工预览，不交给搜索策略。"""
        self._require_image()
        return self._image.copy()

    def observe(self, position: tuple[int, int]) -> np.ndarray:
        patch = self.region_image(position)
        row, col = position
        patch = ImageOps.pad(patch, (60, 60), method=Image.Resampling.LANCZOS,
                             color=(235, 235, 235))
        visit_index = int(self._visits[row, col])
        sequence = np.random.SeedSequence([self.noise_seed, self._image_seed,
                                           int(row), int(col), visit_index, 27183])
        rng = np.random.Generator(np.random.PCG64(sequence))
        result = degrade_patch(patch, self.vision_config, rng)
        self._visits[row, col] += 1
        return result

    def observation_interface(self) -> ObservationInterface:
        return ObservationInterface(self)
