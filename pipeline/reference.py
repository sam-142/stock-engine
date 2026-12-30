"""Plain Python versions of the engine's steps, used to check the C++ in the tests.

These follow the definitions as directly as possible and are slow on purpose: the C++ groups
sales together to save time, so agreeing with it means the shortcut is right.
"""

import csv
import math
from collections import defaultdict
from pathlib import Path

from pipeline.parse_export import SIZES


def read_designs(folder: Path) -> dict[tuple, tuple[list, dict]]:
    """For each design: its sales as (minute, size), and the minute each stocked size ran out."""
    designs = defaultdict(lambda: ([], {}))
    key = lambda row: (row["launch"], row["design"], row["colour"], row["kind"])
    with open(folder / "sizes.csv", newline="") as file:
        for row in csv.DictReader(file):
            designs[key(row)][1][row["size"]] = float(row["sold_out_minute"] or math.inf)
    with open(folder / "sales.csv", newline="") as file:
        for row in csv.DictReader(file):
            designs[key(row)][0].append((float(row["minute"]), row["size"]))
    return dict(designs)


def size_speeds(designs: list[tuple[list, dict]], rounds: int = 500) -> dict[str, float]:
    sold = {size: 0.5 for size in SIZES}
    choices = []  # for each sale, the sizes that were in stock
    for sales, sold_out in designs:
        for minute, size in sales:
            sold[size] += 1
            choices.append([s for s in SIZES if s in sold_out and minute <= sold_out[s]])
    known = {size for choice in choices for size in choice}

    speed = {size: 1 / len(SIZES) if size in known else 0.0 for size in SIZES}
    for _ in range(rounds if known else 0):
        chances = {size: 0.5 for size in SIZES}
        for choice in choices:
            in_stock = sum(speed[size] for size in choice)
            for size in choice:
                chances[size] += 1 / in_stock
        speed = {size: sold[size] / chances[size] if size in known else 0.0 for size in SIZES}
        total = sum(speed.values())
        speed = {size: value / total for size, value in speed.items()}
    return speed


def forecast_range(results: list[tuple[int, bool]], level: float = 50, level_sd: float = 1.0,
                   spread: float = 8, spread_sd: float = 0.8, most: int = 800) -> tuple[int, ...]:
    """The 10%, 50% and 90% points of demand for the next design, without any random draws.

    The C++ scores random guesses and plays out random launches. This covers the same guesses
    with an even grid and adds up the chance of every total up to `most`, so the two should
    differ only by the luck of the draw. Each result is (units, sold out).
    """
    steps = [i / 5 for i in range(-20, 21)]  # standard deviations from the middle guess
    totals = [0.0] * most
    for a in steps:
        for b in steps:
            m, r = level * math.exp(level_sd * a), spread * math.exp(spread_sd * b)
            chance = [math.exp(math.lgamma(n + r) - math.lgamma(r) - math.lgamma(n + 1)
                               + r * math.log(r / (r + m)) + n * math.log(m / (r + m)))
                      for n in range(most)]
            weight = math.exp(-(a * a + b * b) / 2)
            for units, sold_out in results:
                weight *= 1 - sum(chance[:units]) if sold_out else chance[units]
            totals = [t + weight * c for t, c in zip(totals, chance)]
    points, reached = [], 0.0
    everything = sum(totals)
    for n, t in enumerate(totals):
        reached += t / everything
        while len(points) < 3 and reached >= (0.1, 0.5, 0.9)[len(points)]:
            points.append(n)
    return tuple(points)
