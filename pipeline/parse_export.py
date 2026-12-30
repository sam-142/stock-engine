"""Read a Shopify order export, keeping only what the engine needs.

The export has two kinds of row, told apart by their width:

* The first item of an order: 67 or 79 columns. Only the first 60 line up with the
  header, because the 67-column rows leave out blanks after that.
* Each extra item in the same order: 31 or 43 columns, in a layout of its own.

Customer details are never copied out of a row, and errors never quote one.
"""

import csv
from dataclasses import dataclass
from datetime import datetime
from decimal import Decimal, InvalidOperation
from pathlib import Path

FIRST_ITEM_WIDTHS = {67, 79}
EXTRA_ITEM_WIDTHS = {31, 43}
ALIGNED_COLUMNS = 60
SIZES = ("XS", "S", "M", "L", "XL")

# Where the extra-item rows keep the fields we use.
EXTRA_ORDER, EXTRA_CREATED, EXTRA_QUANTITY, EXTRA_NAME, EXTRA_PRICE = 0, 3, 4, 5, 6


class ExportError(ValueError):
    """The export does not look the way this parser expects."""


@dataclass(frozen=True)
class Item:
    design: str
    colour: str  # "" when the design has only one
    size: str
    quantity: int
    unit_price: Decimal

    @property
    def kind(self) -> str:
        return self.design.split()[-1].lower()


@dataclass(frozen=True)
class Order:
    number: int
    placed_at: datetime
    refunded: bool
    cancelled: bool
    items: tuple[Item, ...]


def parse_item(name: str, quantity: str, price: str) -> Item:
    """Split names like "Comet tee - Black / S" or "Orbit shorts - M"."""
    design, _, variant = name.rpartition(" - ")
    colour, _, size = variant.rpartition(" / ")
    if not design or size not in SIZES:
        raise ValueError("unrecognised product name")
    return Item(design, colour, size, int(quantity), Decimal(price))


def parse_time(text: str) -> datetime:
    return datetime.strptime(text, "%Y-%m-%d %H:%M:%S %z")


def read_export(path: Path) -> list[Order]:
    firsts: dict[int, dict] = {}
    extras: list[tuple[int, int, datetime, Item]] = []

    with open(path, encoding="utf-8-sig", newline="") as file:
        reader = csv.reader(file)
        header = next(reader, [])
        try:
            column = {
                name: header.index(name, 0, ALIGNED_COLUMNS)
                for name in (
                    "Name", "Created at", "Cancelled at", "Subtotal", "Discount Amount",
                    "Refunded Amount", "Lineitem quantity", "Lineitem name", "Lineitem price",
                )
            }
        except ValueError:
            raise ExportError("the header is missing a column this parser needs") from None

        for row in reader:
            line = reader.line_num
            try:
                if len(row) in FIRST_ITEM_WIDTHS:
                    get = lambda name: row[column[name]]
                    number = int(get("Name").removeprefix("#"))
                    if number in firsts:
                        raise ValueError("order appears twice")
                    firsts[number] = {
                        "placed_at": parse_time(get("Created at")),
                        "refunded": Decimal(get("Refunded Amount")) > 0,
                        "cancelled": get("Cancelled at") != "",
                        "items_total": Decimal(get("Subtotal")) + Decimal(get("Discount Amount")),
                        "items": [parse_item(get("Lineitem name"), get("Lineitem quantity"),
                                             get("Lineitem price"))],
                    }
                elif len(row) in EXTRA_ITEM_WIDTHS:
                    extras.append((
                        line,
                        int(row[EXTRA_ORDER].removeprefix("#")),
                        parse_time(row[EXTRA_CREATED]),
                        parse_item(row[EXTRA_NAME], row[EXTRA_QUANTITY], row[EXTRA_PRICE]),
                    ))
                else:
                    raise ValueError("unexpected width")
            except (ValueError, InvalidOperation):
                # "from None" keeps the original message, which may quote the row, out of logs.
                raise ExportError(f"line {line} ({len(row)} columns) could not be read") from None

    for line, number, placed_at, item in extras:
        if number not in firsts or firsts[number]["placed_at"] != placed_at:
            raise ExportError(f"line {line} does not match the order it belongs to")
        firsts[number]["items"].append(item)

    orders = []
    for number, first in sorted(firsts.items()):
        total = sum(item.quantity * item.unit_price for item in first["items"])
        if total != first["items_total"]:
            raise ExportError(f"order {number}: items do not add up to the subtotal")
        orders.append(Order(number, first["placed_at"], first["refunded"], first["cancelled"],
                            tuple(first["items"])))
    return orders
