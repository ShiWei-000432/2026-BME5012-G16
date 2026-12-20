"""成员 A：按注视区域返回 RGB uint8 的低分辨率观察。"""

from __future__ import annotations

import json
from dataclasses import asdict, dataclass
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

from scene_generator import SceneConfig, generate_scene, require_integer


@dataclass(frozen=True)
class VisionConfig:
    """亮度为乘数；noise_std 是归一化到 0~1 后的加性噪声标准差。"""

    observation_size: int = 16
    brightness: float = 0.35
    noise_std: float = 0.05
    blur_radius: float = 1.2

    def __post_init__(self) -> None:
        require_integer(self.observation_size, "observation_size", 1)
        for name in ("brightness", "noise_std", "blur_radius"):
            value = getattr(self, name)
            if isinstance(value, bool) or not isinstance(value, (int, float)):
                raise ValueError(f"{name} must be a finite number")
            if not np.isfinite(value):
                raise ValueError(f"{name} must be a finite number")
        if not 0 <= self.brightness <= 1:
            raise ValueError("brightness must be between 0 and 1")
        if self.noise_std < 0 or self.blur_radius < 0:
            raise ValueError("noise_std and blur_radius must be non-negative")


def degrade_patch(patch: Image.Image, config: VisionConfig,
                  rng: np.random.Generator | None = None) -> np.ndarray:
    """合成场景与照片共用的视觉退化处理。patch 应为 RGB 图像。"""
    if config.blur_radius > 0:
        patch = patch.filter(ImageFilter.GaussianBlur(config.blur_radius))
    size = config.observation_size
    patch = patch.resize((size, size), Image.Resampling.BOX)
    pixels = np.asarray(patch, dtype=np.float32) / 255.0
    pixels = pixels * config.brightness
    if config.noise_std > 0:
        if rng is None:
            raise ValueError("A seeded random generator is required when noise is enabled")
        pixels = pixels + rng.normal(0.0, config.noise_std, pixels.shape)
    return np.rint(np.clip(pixels, 0.0, 1.0) * 255).astype(np.uint8)


class ObservationInterface:
    """交给 C 的窄接口：仅能观察和读取图像、网格尺寸，没有真值方法。

    这是防止意外使用真值的接口约定，不是 Python 代码执行的安全沙箱。
    """

    __slots__ = ("__observe", "__grid_size", "__observation_shape")

    def __init__(self, environment) -> None:
        self.__observe = environment.observe
        self.__grid_size = environment.grid_size
        size = environment.vision_config.observation_size
        self.__observation_shape = (size, size, 3)

    @property
    def grid_size(self) -> tuple[int, int]:
        return self.__grid_size

    @property
    def observation_shape(self) -> tuple[int, int, int]:
        return self.__observation_shape

    def observe(self, position: tuple[int, int]) -> np.ndarray:
        return self.__observe(position)


class VisionEnvironment:
    """由 D 持有的完整环境；reset() 返回 None，observe() 仅返回图片。

    相同 scene_seed / noise_seed 下，同一格的第 k 次观察完全一致，
    与观察其他格子的先后顺序无关，便于三种策略公平使用相同噪声样本。
    """

    def __init__(self, seed: int = 42, *, noise_seed: int | None = None,
                 scene_config: SceneConfig | None = None,
                 vision_config: VisionConfig | None = None) -> None:
        self.seed = require_integer(seed, "seed")
        self.noise_seed = self.seed if noise_seed is None else require_integer(noise_seed, "noise_seed")
        self.scene_config = scene_config or SceneConfig()
        self.vision_config = vision_config or VisionConfig()
        self._episode = 0
        self._scene = None
        self._scene_seed = None
        self._active_noise_seed = None
        self._visits = np.zeros(self.scene_config.grid_size, dtype=np.int64)

    @property
    def grid_size(self) -> tuple[int, int]:
        return self.scene_config.grid_size

    def reset(self, *, scene_seed: int | None = None,
              noise_seed: int | None = None) -> None:
        """清空观察次数并生成场景。固定场景重放时显式传 scene_seed。"""
        if scene_seed is None:
            if self._episode == 0:
                scene_seed = self.seed
            else:
                sequence = np.random.SeedSequence([self.seed, self._episode, 8101])
                scene_seed = int(sequence.generate_state(1, dtype=np.uint64)[0])
        scene_seed = require_integer(scene_seed, "scene_seed")
        active_noise_seed = self.noise_seed if noise_seed is None else require_integer(noise_seed, "noise_seed")
        new_scene = generate_scene(scene_seed, self.scene_config)
        self._scene = new_scene
        self._scene_seed = scene_seed
        self._active_noise_seed = active_noise_seed
        self._visits.fill(0)
        self._episode += 1
        return None

    def _require_scene(self) -> None:
        if self._scene is None:
            raise RuntimeError("Call env.reset() before observing or exporting a scene")

    def _validate_position(self, position: tuple[int, int]) -> tuple[int, int]:
        if not isinstance(position, (tuple, list)) or len(position) != 2:
            raise ValueError("position must be (row, column)")
        row, col = (require_integer(value, "position index") for value in position)
        rows, cols = self.scene_config.grid_size
        if row >= rows or col >= cols:
            raise ValueError(f"position {(row, col)} is outside grid {(rows, cols)}")
        return row, col

    def observe(self, position: tuple[int, int]) -> np.ndarray:
        """返回 (16,16,3) RGB uint8 图片，值域 0~255，不返回其他字段。"""
        self._require_scene()
        row, col = self._validate_position(position)
        side = self.scene_config.cell_size
        box = (col * side, row * side, (col + 1) * side, (row + 1) * side)
        patch = self._scene.image.crop(box)
        config = self.vision_config
        # 对每个格子的第 k 次观察单独派生随机数，避免策略顺序影响噪声分配。
        visit_index = int(self._visits[row, col])
        rng = None
        if config.noise_std > 0:
            sequence = np.random.SeedSequence([
                self._active_noise_seed, self._scene_seed, row, col, visit_index, 27183,
            ])
            rng = np.random.Generator(np.random.PCG64(sequence))
        result = degrade_patch(patch, config, rng)
        self._visits[row, col] += 1
        return result

    def observation_interface(self) -> ObservationInterface:
        """D 将返回值交给 C，而不是把完整环境交给 C。"""
        return ObservationInterface(self)

    def get_evaluation_data(self) -> dict:
        """仅 D/评估使用，包含真实目标位置。C 不调用此方法。"""
        self._require_scene()
        data = self._scene.evaluation_data()
        data["noise_seed"] = self._active_noise_seed
        data["vision_config"] = asdict(self.vision_config)
        return data

    def export_evaluation(self, output_directory: str | Path) -> Path:
        """仅评估用：导出高清图及真值。标签不会画到传感器图像上。"""
        self._require_scene()
        output_directory = Path(output_directory)
        output_directory.mkdir(parents=True, exist_ok=True)
        self._scene.image.save(output_directory / "full_scene.png")
        (output_directory / "ground_truth.json").write_text(
            json.dumps(self.get_evaluation_data(), ensure_ascii=False, indent=2),
            encoding="utf-8",
        )
        return output_directory
