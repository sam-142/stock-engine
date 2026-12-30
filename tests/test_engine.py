"""Check the C++ engine against the plain Python version, on the same files."""

import csv
import os
import subprocess

import pytest

from pipeline.database import load, read_launches, write_engine_files
from pipeline.parse_export import SIZES, read_export
from pipeline.reference import forecast_range, read_designs, size_speeds
from tests.conftest import EXAMPLE, ROOT, SCHEMA

ENGINE = ROOT / "build" / "stock_engine"


def run(*args):
    if not ENGINE.exists() and not os.environ.get("CI"):
        pytest.skip("the engine is not built: cmake -S engine -B build && cmake --build build")
    done = subprocess.run([ENGINE, *map(str, args)], capture_output=True, text=True, check=True)
    return list(csv.DictReader(done.stdout.splitlines()))


def compare(folder, launch=None, kind=None):
    options = [*(["--launch", launch] if launch else []), *(["--kind", kind] if kind else [])]
    rows = run("speeds", folder, *options)
    cpp = {row["size"]: float(row["share_by_speed"]) for row in rows}
    python = size_speeds([value for key, value in read_designs(folder).items()
                          if launch in (None, key[0]) and kind in (None, key[3])])
    assert cpp == pytest.approx(python, abs=1e-8)
    return cpp


@pytest.mark.parametrize("seed", range(1, 11))
def test_simulated_launches(tmp_path, seed):
    run("simulate", tmp_path, "--seed", seed)
    compare(tmp_path)


def test_example_export(conn, tmp_path):
    load(conn, read_export(EXAMPLE), read_launches(), SCHEMA)
    write_engine_files(conn, tmp_path, SCHEMA)
    compare(tmp_path, kind="tee")
    compare(tmp_path, "2025-08", "tee")
    shorts = compare(tmp_path, kind="shorts")
    assert shorts["XS"] == shorts["XL"] == 0


def close_to(expected):
    """Within 2 items or 3%: the C++ forecasts use random draws, the Python ones do not."""
    return pytest.approx(expected, abs=2, rel=0.03)


def ranges(rows):
    return [int(row[name]) for row in rows for name in ("low", "middle", "high")]


def test_forecast_matches_the_exact_calculation(conn, tmp_path):
    load(conn, read_export(EXAMPLE), read_launches(), SCHEMA)
    write_engine_files(conn, tmp_path, SCHEMA)
    results = {}
    for (launch, design, _, kind), (sales, sold_out) in read_designs(tmp_path).items():
        if kind == "tee":
            units, out = results.get((launch, design), (0, False))
            results[launch, design] = (units + len(sales),
                                       out or any(m != float("inf") for m in sold_out.values()))
    assert any(out for _, out in results.values()) and not all(out for _, out in results.values())
    rows = run("forecast", tmp_path, "--kind", "tee")
    assert ranges(rows[-1:]) == close_to(list(forecast_range(list(results.values()))))
    before = [result for (launch, _), result in results.items() if launch < "2025-08"]
    rows = run("forecast", tmp_path, "--kind", "tee", "--before", "2025-08")
    assert ranges(rows[-1:]) == close_to(list(forecast_range(before)))


def test_forecast_repeats_and_barely_depends_on_the_seed(tmp_path):
    run("simulate", tmp_path)
    first, again, other = (run("forecast", tmp_path, "--kind", "tee", "--seed", seed)
                           for seed in (1, 1, 2))
    assert first == again
    assert ranges(other) == close_to(ranges(first))


def test_real_forecasts(conn, tmp_path, real_export):
    """The forecast table in the design. Runs only where the private export exists."""
    load(conn, read_export(real_export), read_launches(), SCHEMA)
    write_engine_files(conn, tmp_path, SCHEMA)
    rows = run("backtest", tmp_path, "--kind", "tee", "--using", "results")
    assert ranges(rows) == close_to([41, 85, 159, 44, 81, 134, 48, 80, 122, 50, 81, 124])


def test_real_export(conn, tmp_path, real_export):
    """The size table in the design. Runs only where the private export exists."""
    load(conn, read_export(real_export), read_launches(), SCHEMA)
    write_engine_files(conn, tmp_path, SCHEMA)
    august = compare(tmp_path, "2025-08", "tee")
    assert august == pytest.approx(dict(zip(SIZES, (0.15, 0.24, 0.32, 0.21, 0.07))), abs=0.01)
    every_launch = compare(tmp_path, kind="tee")
    assert every_launch == pytest.approx(dict(zip(SIZES, (0.21, 0.25, 0.28, 0.18, 0.08))), abs=0.01)
