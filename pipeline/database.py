"""Store clean orders in PostgreSQL and write the files the C++ engine reads."""

import csv
import os
from dataclasses import dataclass
from datetime import datetime
from pathlib import Path

import psycopg
from psycopg import sql

from pipeline.parse_export import Order

ROOT = Path(__file__).parent.parent
DEFAULT_URL = "postgresql://stock:stock@127.0.0.1:5433/stock"


@dataclass(frozen=True)
class Launch:
    name: str
    opened_at: datetime
    assumed_sold_out: tuple[str, ...]


def connect() -> psycopg.Connection:
    return psycopg.connect(os.environ.get("DATABASE_URL", DEFAULT_URL), connect_timeout=5)


def read_launches(path: Path = ROOT / "config" / "launches.csv") -> list[Launch]:
    with open(path, newline="") as file:
        launches = [
            Launch(row["launch"], datetime.fromisoformat(row["opened_at"]),
                   tuple(row["assumed_sold_out"].split()))
            for row in csv.DictReader(file)
        ]
    return sorted(launches, key=lambda launch: launch.opened_at)


def launch_of(placed_at: datetime, launches: list[Launch]) -> str | None:
    """The latest launch already open, or None for test orders placed before the first."""
    open_already = [launch.name for launch in launches if launch.opened_at <= placed_at]
    return open_already[-1] if open_already else None


def load(conn: psycopg.Connection, orders: list[Order], launches: list[Launch],
         schema: str = "stock") -> None:
    """Replace everything in the schema. If any step fails, the old data stays."""
    name = sql.Identifier(schema)
    with conn.transaction(), conn.cursor() as cur:
        cur.execute(sql.SQL("DROP SCHEMA IF EXISTS {} CASCADE").format(name))
        cur.execute(sql.SQL("CREATE SCHEMA {}").format(name))
        cur.execute(sql.SQL("SET LOCAL search_path TO {}").format(name))
        cur.execute((ROOT / "sql" / "schema.sql").read_text())

        cur.executemany("INSERT INTO launches VALUES (%s, %s, %s)",
                        [(l.name, l.opened_at, list(l.assumed_sold_out)) for l in launches])

        products = {(i.design, i.colour, i.size): i.kind for o in orders for i in o.items}
        ids = {}
        for (design, colour, size), kind in sorted(products.items()):
            cur.execute("INSERT INTO products (design, kind, colour, size) "
                        "VALUES (%s, %s, %s, %s) RETURNING product_id", (design, kind, colour, size))
            ids[design, colour, size] = cur.fetchone()[0]

        cur.executemany("INSERT INTO orders VALUES (%s, %s, %s, %s, %s)",
                        [(o.number, launch_of(o.placed_at, launches), o.placed_at, o.refunded,
                          o.cancelled) for o in orders])
        cur.executemany("INSERT INTO items VALUES (%s, %s, %s, %s, %s)",
                        [(o.number, line, ids[i.design, i.colour, i.size], i.quantity, i.unit_price)
                         for o in orders for line, i in enumerate(o.items, start=1)])

        cur.execute("SELECT (SELECT count(*) FROM orders), (SELECT sum(quantity) FROM items)")
        expected = (len(orders), sum(i.quantity for o in orders for i in o.items))
        if cur.fetchone() != expected:
            raise RuntimeError("the database totals do not match the export")


def launch_summary(conn: psycopg.Connection, schema: str = "stock") -> list[tuple]:
    """Launch, items, items in the first hour, items in the first 24 hours."""
    return conn.execute(sql.SQL(
        "SELECT launch, count(*), count(*) FILTER (WHERE minute < 60), "
        "count(*) FILTER (WHERE minute < 1440) FROM {}.sales GROUP BY launch ORDER BY launch"
    ).format(sql.Identifier(schema))).fetchall()


def write_engine_files(conn: psycopg.Connection, folder: Path, schema: str = "stock") -> None:
    """Write sales.csv (one row per item) and sizes.csv (when each size ran out)."""
    folder.mkdir(parents=True, exist_ok=True)
    for view in ("sales", "sizes"):
        cur = conn.execute(sql.SQL("SELECT * FROM {}.{} ORDER BY 1, 2, 3, 6, 5").format(
            sql.Identifier(schema), sql.Identifier(view)))
        rows = cur.fetchall()
        if any("," in str(value) or '"' in str(value) for row in rows for value in row):
            raise ValueError("the engine files cannot hold commas or quotes in product names")
        with open(folder / f"{view}.csv", "w", newline="") as file:
            writer = csv.writer(file, lineterminator="\n")
            writer.writerow(column.name for column in cur.description)
            writer.writerows(rows)
