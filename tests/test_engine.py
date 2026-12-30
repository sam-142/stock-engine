"""Check the C++ engine against the plain Python version, on the same files."""

import csv
import os
import subprocess

import pytest

from pipeline.database import load, read_launches, write_engine_files
from pipeline.parse_export import SIZES, read_export
from pipeline.reference import read_designs, size_speeds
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


def test_real_export(conn, tmp_path, real_export):
    """The size table in the design. Runs only where the private export exists."""
    load(conn, read_export(real_export), read_launches(), SCHEMA)
    write_engine_files(conn, tmp_path, SCHEMA)
    august = compare(tmp_path, "2025-08", "tee")
    assert august == pytest.approx(dict(zip(SIZES, (0.15, 0.24, 0.32, 0.21, 0.07))), abs=0.01)
    every_launch = compare(tmp_path, kind="tee")
    assert every_launch == pytest.approx(dict(zip(SIZES, (0.21, 0.25, 0.28, 0.18, 0.08))), abs=0.01)
