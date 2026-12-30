import os
from pathlib import Path

import psycopg
import pytest

from pipeline.database import connect

ROOT = Path(__file__).parent.parent
EXAMPLE = ROOT / "examples" / "made_up_export.csv"
SCHEMA = "stock_test"  # never the schema that holds the real import


@pytest.fixture
def conn():
    try:
        connection = connect()
    except psycopg.OperationalError:
        if os.environ.get("CI"):
            raise
        pytest.skip("PostgreSQL is not running: docker compose up -d --wait")
    with connection:
        yield connection
        connection.rollback()
        connection.execute(f"DROP SCHEMA IF EXISTS {SCHEMA} CASCADE")


@pytest.fixture
def real_export():
    found = sorted((ROOT / "private").glob("orders_export*.csv"))
    if not found:
        pytest.skip("the real export is not on this computer")
    return found[0]
