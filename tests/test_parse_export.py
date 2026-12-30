import csv
from collections import Counter
from decimal import Decimal

import pytest

from pipeline.parse_export import ExportError, Item, parse_item, read_export
from tests.conftest import EXAMPLE


def rows():
    with open(EXAMPLE, newline="") as file:
        return list(csv.reader(file))


def write(path, changed):
    with open(path, "w", newline="") as file:
        csv.writer(file).writerows(changed)
    return path


def test_example_covers_every_row_layout():
    assert set(Counter(len(row) for row in rows()[1:])) == {31, 43, 67, 79}


def test_every_item_is_read():
    orders = read_export(EXAMPLE)
    assert sum(len(order.items) for order in orders) == len(rows()) - 1
    assert any(len(order.items) > 1 for order in orders)
    assert any(item.quantity > 1 for order in orders for item in order.items)
    assert any(order.refunded for order in orders)


def test_product_names():
    assert parse_item("Comet tee - Black / S", "2", "20.00") == Item(
        "Comet tee", "Black", "S", 2, Decimal("20.00"))
    shorts = parse_item("Orbit shorts - M", "1", "35.00")
    assert (shorts.colour, shorts.size, shorts.kind) == ("", "M", "shorts")
    with pytest.raises(ValueError):
        parse_item("Gift card", "1", "20.00")


def test_unknown_layout_is_refused_without_quoting_the_row(tmp_path):
    changed = rows()
    changed[1] = changed[1][:50]
    with pytest.raises(ExportError) as error:
        read_export(write(tmp_path / "bad.csv", changed))
    assert "line 2 (50 columns)" in str(error.value)
    assert "example.com" not in str(error.value)


def test_a_missing_item_is_noticed(tmp_path):
    changed = rows()
    del changed[next(i for i, row in enumerate(changed) if len(row) < 60)]
    with pytest.raises(ExportError, match="do not add up"):
        read_export(write(tmp_path / "bad.csv", changed))


def test_an_item_without_its_order_is_noticed(tmp_path):
    changed = rows()
    extra = next(row for row in changed if len(row) < 60)
    changed = [row for row in changed if row is extra or row[0] != extra[0]]
    with pytest.raises(ExportError, match="does not match the order"):
        read_export(write(tmp_path / "bad.csv", changed))
