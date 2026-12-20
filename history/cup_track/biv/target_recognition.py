"""成员 B：低分辨率视觉识别模块。

对外主接口（与小组约定一致）：
    score = recognize_target(observation, target="cup")

score 为 0~1 连续目标匹配分数，不自动等于概率。

设计原则：
1. 不训练 CNN；
2. 使用 A 模块的 render_object() 独立制作模板，不读取测试场景真值；
3. 用多颜色、多角度、多尺度、多偏移模板覆盖 A 场景中的物体变化；
4. 用归一化互相关 NCC 做模板匹配；
5. 默认阈值只是占位值，必须在验证集上用 evaluate_target_recognition.py 校准。
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Literal

import numpy as np
from PIL import Image

from scene_generator import OBJECT_KINDS, PALETTE, render_object
from vision_simulator import VisionConfig, degrade_patch


TargetKind = Literal["cup", "bottle", "book"]


@dataclass(frozen=True)
class TemplateConfig:
    """模板库配置。默认参数对应 A 模块默认 60×60 格子、16×16 观察。"""

    angles: tuple[float, ...] = (-12.0, -6.0, 0.0, 6.0, 12.0)
    scales: tuple[float, ...] = (0.68, 0.76, 0.84)
    offsets_per_combo: int = 3
    cell_size: int = 60

    def __post_init__(self) -> None:
        if not self.angles:
            raise ValueError("angles must be non-empty")
        if not self.scales:
            raise ValueError("scales must be non-empty")
        if self.offsets_per_combo < 1:
            raise ValueError("offsets_per_combo must be >= 1")
        if self.cell_size < 24:
            raise ValueError("cell_size must be >= 24")


_DEFAULT_VISION_CONFIG = VisionConfig()
_DEFAULT_TEMPLATE_SEED = 20260701
_DEFAULT_TEMPLATE_CONFIG = TemplateConfig()

# 默认阈值只是可运行占位值。科学实验前必须用验证集校准。
# 格式：target -> (low, high)
# score >= high: 可能有目标
# score <= low:  可能无目标
# 中间：暂时无法确认
_THRESHOLDS: dict[str, tuple[float, float]] = {
    "cup": (0.40, 0.60),
    "bottle": (0.40, 0.60),
    "book": (0.40, 0.60),
}


@dataclass
class _TemplateBank:
    target: str
    normalized: np.ndarray  # shape: (N, D)，每行已中心化并归一化
    template_count: int


_CACHE: dict[tuple, _TemplateBank] = {}


def _vision_key(config: VisionConfig) -> tuple:
    return (
        int(config.observation_size),
        float(config.brightness),
        float(config.noise_std),
        float(config.blur_radius),
    )


def _coerce_observation(observation) -> np.ndarray:
    """接受 numpy 数组或 PIL RGB 图像，统一为 uint8 H×W×3。"""
    if isinstance(observation, Image.Image):
        arr = np.asarray(observation.convert("RGB"))
    else:
        arr = np.asarray(observation)

    if arr.ndim != 3 or arr.shape[2] != 3:
        raise ValueError("observation must be H×W×3 RGB")

    if arr.dtype == np.uint8:
        return arr

    if np.issubdtype(arr.dtype, np.floating):
        arr = arr.astype(np.float32, copy=False)
        if arr.size and float(np.nanmax(arr)) <= 1.0:
            arr = arr * 255.0
        return np.rint(np.clip(arr, 0.0, 255.0)).astype(np.uint8)

    return np.clip(arr, 0, 255).astype(np.uint8)


def _build_template_bank(
    target: str,
    vision_config: VisionConfig,
    template_seed: int,
    template_config: TemplateConfig,
) -> _TemplateBank:
    """用 render_object 生成目标类别的多模板，并做与 A 一致的视觉退化。"""
    if target not in OBJECT_KINDS:
        raise ValueError(f"target must be one of {OBJECT_KINDS}")

    # 模板本身不加入随机噪声；observation 中已有噪声。
    clean_vision = VisionConfig(
        observation_size=vision_config.observation_size,
        brightness=vision_config.brightness,
        noise_std=0.0,
        blur_radius=vision_config.blur_radius,
    )

    kind_offset = OBJECT_KINDS.index(target) * 100003
    rng = np.random.default_rng(int(template_seed) + kind_offset)

    base_bg = np.array((229, 222, 207), dtype=np.int16)
    margin = max(2, template_config.cell_size // 15)
    arrs: list[np.ndarray] = []

    for color in PALETTE:
        for angle in template_config.angles:
            for scale in template_config.scales:
                for _ in range(template_config.offsets_per_combo):
                    icon = render_object(target, color).rotate(
                        angle, Image.Resampling.BICUBIC, expand=True
                    )
                    bbox = icon.getbbox()
                    if bbox is not None:
                        icon = icon.crop(bbox)

                    longest = max(1, int(round(scale * template_config.cell_size)))
                    ratio = longest / max(icon.size)
                    width = max(1, int(round(icon.width * ratio)))
                    height = max(1, int(round(icon.height * ratio)))
                    icon = icon.resize((width, height), Image.Resampling.LANCZOS)

                    max_x = template_config.cell_size - width - margin
                    max_y = template_config.cell_size - height - margin
                    if max_x < margin or max_y < margin:
                        continue

                    offset_x = int(rng.integers(margin, max_x + 1))
                    offset_y = int(rng.integers(margin, max_y + 1))

                    bg = tuple(int(v) for v in base_bg + rng.integers(-5, 6, size=3))
                    patch = Image.new(
                        "RGB",
                        (template_config.cell_size, template_config.cell_size),
                        bg,
                    )
                    patch.paste(icon, (offset_x, offset_y), icon)

                    observation = degrade_patch(patch, clean_vision, None)
                    arrs.append(observation.astype(np.float32).reshape(-1))

    if not arrs:
        raise RuntimeError("No templates generated; check TemplateConfig")

    matrix = np.stack(arrs, axis=0)
    matrix -= matrix.mean(axis=1, keepdims=True)
    norms = np.linalg.norm(matrix, axis=1, keepdims=True)
    valid = norms[:, 0] > 1e-8
    matrix = matrix[valid]
    norms = norms[valid]
    normalized = matrix / norms

    return _TemplateBank(
        target=target,
        normalized=normalized.astype(np.float32, copy=False),
        template_count=int(normalized.shape[0]),
    )


def recognize_target(
    observation,
    target: str = "cup",
    *,
    vision_config: VisionConfig | None = None,
    template_seed: int | None = None,
    template_config: TemplateConfig | None = None,
) -> float:
    """对当前 16×16 局部观察输出目标匹配分数。

    参数
    ----
    observation:
        A 模块 observe() 返回的 H×W×3 RGB uint8 图像。
    target:
        "cup" / "bottle" / "book"。
    vision_config:
        若实验修改了亮度、噪声、模糊，应显式传入，或先调用 configure_recognition()。
    template_seed:
        模板库随机种子。固定后结果可复现。
    template_config:
        模板角度/尺度/偏移配置。

    返回
    ----
    float
        0~1 连续匹配分数。不是经过校准的概率。
    """
    if target not in OBJECT_KINDS:
        raise ValueError(f"target must be one of {OBJECT_KINDS}")

    vc = vision_config or _DEFAULT_VISION_CONFIG
    seed = _DEFAULT_TEMPLATE_SEED if template_seed is None else int(template_seed)
    tc = template_config or _DEFAULT_TEMPLATE_CONFIG

    arr = _coerce_observation(observation)
    if arr.shape[0] != vc.observation_size or arr.shape[1] != vc.observation_size:
        raise ValueError(
            f"observation shape {arr.shape} does not match "
            f"vision_config.observation_size={vc.observation_size}"
        )

    key = (target, _vision_key(vc), seed, tc)
    bank = _CACHE.get(key)
    if bank is None:
        bank = _build_template_bank(target, vc, seed, tc)
        _CACHE[key] = bank

    o = arr.astype(np.float32).reshape(-1)
    o -= o.mean()
    o_norm = float(np.linalg.norm(o))
    if o_norm < 1e-8:
        return 0.0

    sims = bank.normalized @ (o / o_norm)
    max_sim = float(np.max(sims))
    return float(np.clip(max_sim, 0.0, 1.0))


def classify_target(
    score: float,
    target: str = "cup",
    *,
    low: float | None = None,
    high: float | None = None,
) -> str:
    """把连续分数转成三种状态：target / no_target / uncertain。"""
    if target not in OBJECT_KINDS:
        raise ValueError(f"target must be one of {OBJECT_KINDS}")

    default_low, default_high = _THRESHOLDS[target]
    low = default_low if low is None else float(low)
    high = default_high if high is None else float(high)

    if not (0.0 <= low <= high <= 1.0):
        raise ValueError("thresholds must satisfy 0 <= low <= high <= 1")

    if score >= high:
        return "target"
    if score <= low:
        return "no_target"
    return "uncertain"


def set_thresholds(target: str, low: float, high: float) -> None:
    """用验证集校准结果设置阈值。"""
    if target not in OBJECT_KINDS:
        raise ValueError(f"target must be one of {OBJECT_KINDS}")
    low = float(low)
    high = float(high)
    if not (0.0 <= low <= high <= 1.0):
        raise ValueError("thresholds must satisfy 0 <= low <= high <= 1")
    _THRESHOLDS[target] = (low, high)


def get_thresholds(target: str = "cup") -> tuple[float, float]:
    if target not in OBJECT_KINDS:
        raise ValueError(f"target must be one of {OBJECT_KINDS}")
    return _THRESHOLDS[target]


def configure_recognition(
    *,
    vision_config: VisionConfig | None = None,
    template_seed: int | None = None,
    template_config: TemplateConfig | None = None,
) -> None:
    """实验开始前统一配置识别模块。所有搜索策略共用同一配置。"""
    global _DEFAULT_VISION_CONFIG, _DEFAULT_TEMPLATE_SEED, _DEFAULT_TEMPLATE_CONFIG

    if vision_config is not None:
        _DEFAULT_VISION_CONFIG = vision_config
    if template_seed is not None:
        _DEFAULT_TEMPLATE_SEED = int(template_seed)
    if template_config is not None:
        _DEFAULT_TEMPLATE_CONFIG = template_config

    _CACHE.clear()


def clear_template_cache() -> None:
    _CACHE.clear()


__all__ = [
    "TemplateConfig",
    "recognize_target",
    "classify_target",
    "set_thresholds",
    "get_thresholds",
    "configure_recognition",
    "clear_template_cache",
]