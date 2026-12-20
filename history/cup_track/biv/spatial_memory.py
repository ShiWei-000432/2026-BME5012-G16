"""Part C: per-fixation spatial memory for one search episode (Python 3.10+)."""

from dataclasses import dataclass, field
from math import isfinite
from typing import Callable

Position = tuple[int, int]  # (x, y), in global scene pixels unless marked local
CoordinateMap = Callable[[Position], Position]


@dataclass(frozen=True)
class Recognition:
    """B's matching score in [0, 1] and optional local (x, y) candidate.

    The score is a normalized matching score, not a calibrated probability.
    When B cannot compute a score, use None. A below-threshold candidate can
    still carry a score and location, so C can consider revisiting its view.
    """

    confidence: float | None
    local_position: Position | None = None

    def __post_init__(self) -> None:
        if self.confidence is not None and (
            not isfinite(self.confidence) or not 0 <= self.confidence <= 1
        ):
            raise ValueError("confidence must be None or a finite score in [0, 1]")
        if self.confidence is None and self.local_position is not None:
            raise ValueError("a candidate location requires a matching score")


@dataclass(frozen=True)
class RegionMemory:
    visits: int
    confidence: float | None
    candidate_position: Position | None
    is_uncertain: bool


@dataclass
class SpatialMemory:
    """Track observations by global fixation. Create a fresh instance per run."""

    detection_threshold: float
    review_margin: float
    _regions: dict[Position, RegionMemory] = field(default_factory=dict, init=False)
    _steps: int = field(default=0, init=False)

    def __post_init__(self) -> None:
        if not 0 < self.detection_threshold <= 1:
            raise ValueError("detection_threshold must be in (0, 1]")
        if not 0 < self.review_margin <= self.detection_threshold:
            raise ValueError("review_margin must be in (0, detection_threshold]")

    @property
    def steps(self) -> int:
        """Number of observations recorded, including repeated fixations."""
        return self._steps

    def get(self, fixation: Position) -> RegionMemory | None:
        """Return the latest state, or None if this fixation is unvisited."""
        return self._regions.get(fixation)


def update(
    fixation: Position,
    recognition: Recognition,
    memory: SpatialMemory,
    *,
    local_to_global: CoordinateMap | None = None,
) -> SpatialMemory:
    """Record one observation in place and return the same memory instance.

    Supply the coordinate mapping from A's current observation whenever B
    returns a local position. The latest score replaces the previous one so a
    revisit can resolve uncertainty. This function never uses scene truth.
    """
    candidate = None
    if recognition.local_position is not None:
        if local_to_global is None:
            raise ValueError("local_to_global is required for a local candidate")
        candidate = local_to_global(recognition.local_position)

    score = recognition.confidence
    is_uncertain = (
        score is not None
        and memory.detection_threshold - memory.review_margin
        <= score < memory.detection_threshold
    )
    previous = memory.get(fixation)
    memory._regions[fixation] = RegionMemory(
        visits=1 if previous is None else previous.visits + 1,
        confidence=score,
        candidate_position=candidate,
        is_uncertain=is_uncertain,
    )
    memory._steps += 1
    return memory
