"""Part C: three strategies that share a fixation grid and observation budget."""

from dataclasses import dataclass
from random import Random
from typing import Literal, Sequence

from spatial_memory import Position, SpatialMemory

Strategy = Literal["random", "fixed", "memory"]


@dataclass(frozen=True)
class Decision:
    next_fixation: Position | None
    reason: str  # stable label for D's trajectory log


class SearchPolicy:
    """Select the next fixation. The caller records observations with update().

    Use a new policy and a new SpatialMemory for every episode. Reuse the same
    grid, initial fixation, detector and max_steps across strategies. The
    initial observation counts against max_steps when recorded in memory.
    D checks the detection threshold and ends successful runs before calling
    the policy again. The policy handles budget and grid exhaustion.
    """

    def __init__(
        self,
        strategy: Strategy,
        fixations: Sequence[Position],
        *,
        max_steps: int,
        seed: int,
        max_revisits_per_fixation: int = 1,
    ) -> None:
        if strategy not in ("random", "fixed", "memory"):
            raise ValueError(f"unknown strategy: {strategy!r}")
        self.fixations = tuple(fixations)
        if not self.fixations or len(set(self.fixations)) != len(self.fixations):
            raise ValueError("fixations must be nonempty and unique")
        if max_steps < 1 or max_revisits_per_fixation < 0:
            raise ValueError("max_steps must be positive and revisit limit nonnegative")
        self.strategy = strategy
        self.max_steps = max_steps
        self.max_revisits = max_revisits_per_fixation
        self._rng = Random(seed)

    def decide(self, memory: SpatialMemory) -> Decision:
        """Return the next fixation and the reason to record for this step."""
        if memory.steps >= self.max_steps:
            return Decision(None, "budget_exhausted")
        if self.strategy == "random":
            # Sampling with replacement intentionally allows redundant visits.
            return Decision(self._rng.choice(self.fixations), "random")

        unvisited: Position | None = None
        review: Position | None = None
        review_score = -1.0
        for fixation in self.fixations:
            state = memory.get(fixation)
            if state is None:
                if self.strategy == "fixed":
                    return Decision(fixation, "fixed_order")
                if unvisited is None:
                    unvisited = fixation
            elif (
                self.strategy == "memory"
                and state.is_uncertain
                and state.visits <= self.max_revisits
                and state.confidence is not None
                and state.confidence > review_score
            ):
                review, review_score = fixation, state.confidence

        # Confirm strong but inconclusive matches before resuming coverage.
        # At most one revisit per fixation by default; ties use grid order.
        if review is not None:
            return Decision(review, "review_uncertain")
        if unvisited is not None:
            return Decision(unvisited, "explore_unvisited")
        return Decision(None, "grid_exhausted")

    def choose(self, memory: SpatialMemory) -> Position | None:
        """Return only the next fixation. Use decide() instead to log why."""
        return self.decide(memory).next_fixation
