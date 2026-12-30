import csv

import pytest

from pipeline.database import launch_summary, load, read_launches, write_engine_files
from pipeline.parse_export import read_export
from tests.conftest import EXAMPLE, SCHEMA
from tests.customer_details import all_cells, count_leaks, details_in


def items_in(orders):
    return sum(item.quantity for order in orders for item in order.items)


def test_totals_match_the_export(conn):
    orders = read_export(EXAMPLE)
    load(conn, orders, read_launches(), SCHEMA)
    summary = launch_summary(conn, SCHEMA)
    assert [row[0] for row in summary] == ["2025-05", "2025-06", "2025-08"]
    assert sum(row[1] for row in summary) == items_in(orders) - 1  # the test order


def test_importing_twice_changes_nothing(conn):
    orders = read_export(EXAMPLE)
    load(conn, orders, read_launches(), SCHEMA)
    before = launch_summary(conn, SCHEMA)
    load(conn, orders, read_launches(), SCHEMA)
    assert launch_summary(conn, SCHEMA) == before


def test_no_customer_details_are_stored(conn):
    load(conn, read_export(EXAMPLE), read_launches(), SCHEMA)
    details, cells = details_in(EXAMPLE), all_cells(conn, SCHEMA)
    assert len(details) > 200 and len(cells) > 200
    assert count_leaks(details, cells) == 0


def test_the_leak_check_can_fail(conn):
    load(conn, read_export(EXAMPLE), read_launches(), SCHEMA)
    conn.execute(f"UPDATE {SCHEMA}.products SET colour = 'for customer1005@example.com' "
                 "WHERE product_id = 1")
    assert count_leaks(details_in(EXAMPLE), all_cells(conn, SCHEMA)) > 0


def test_engine_files(conn, tmp_path):
    orders = read_export(EXAMPLE)
    load(conn, orders, read_launches(), SCHEMA)
    write_engine_files(conn, tmp_path, SCHEMA)
    with open(tmp_path / "sales.csv", newline="") as file:
        sales = list(csv.DictReader(file))
    with open(tmp_path / "sizes.csv", newline="") as file:
        sizes = list(csv.DictReader(file))
    assert len(sales) == items_in(orders) - 1
    # Only August tees are assumed to have sold out.
    assert {(s["launch"], s["kind"]) for s in sizes if s["sold_out_minute"]} == {("2025-08", "tee")}
    assert {s["size"] for s in sizes if s["kind"] == "shorts"} == {"S", "M", "L"}
    assert count_leaks(details_in(EXAMPLE), {(tmp_path / "sales.csv").read_text().lower()}) == 0


def test_real_export(conn, real_export):
    """The numbers in the design. Runs only where the private export exists."""
    orders = read_export(real_export)
    assert (len(orders), items_in(orders)) == (406, 465)
    load(conn, orders, read_launches(), SCHEMA)
    assert launch_summary(conn, SCHEMA) == [
        ("2025-05", 93, 33, 60), ("2025-06", 154, 65, 86), ("2025-08", 217, 133, 193)]
    details = details_in(real_export)
    assert len(details) > 2000, "the check has too few details to search for"
    leaks = count_leaks(details, all_cells(conn, SCHEMA))
    assert leaks == 0
