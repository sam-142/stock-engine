"""Look for customer details from an export anywhere in the database."""

import csv

from psycopg import sql


def details_in(path) -> set[str]:
    """Every name, email, phone number, address, reference and postcode in an export."""
    private = ("Email", "Name", "Street", "Address1", "Address2", "Company", "City", "Zip",
               "Phone", "Payment Reference", "Note Attributes", "Id")
    found = set()
    with open(path, encoding="utf-8-sig", newline="") as file:
        header, *rows = csv.reader(file)
    for row in rows:
        if len(row) < 60:
            found |= {row[1], *(cell for cell in row[24:] if cell != "paid")}
            continue
        for name, cell in zip(header[1:60], row[1:60]):  # column 0 is the order number
            if name in private or name.startswith(("Billing", "Shipping ")) and name.endswith(private):
                found.add(cell)
        found |= {cell for cell in row[60:] if any(c.isdigit() for c in cell)}  # phones, references
    details = {cell.strip().lower() for cell in found if cell.strip()}

    # Two kinds of match mean nothing, so they are not searched for: bare numbers of up to four
    # digits (a house number equals some row's id) and words in a product's own name (a city).
    products = " ".join(row[17] if len(row) >= 60 else row[5] for row in rows).lower()
    return {d for d in details if not (d.isdigit() and len(d) <= 4) and d not in products}


def all_cells(conn, schema) -> set[str]:
    """Every value in every column of every table and view, as lower-case text."""
    columns = conn.execute("SELECT table_name, column_name FROM information_schema.columns "
                           "WHERE table_schema = %s", (schema,)).fetchall()
    cells = set()
    for table, column in columns:
        cells |= {value.lower() for (value,) in conn.execute(
            sql.SQL("SELECT DISTINCT {}::text FROM {}.{} WHERE {} IS NOT NULL").format(
                *map(sql.Identifier, (column, schema, table, column))))}
    return cells


def count_leaks(details: set[str], cells: set[str]) -> int:
    """A whole cell that matches, or a longer detail inside a cell. Returns a count only, so
    that a failing test never prints anyone's details."""
    text = "\n".join(cells)
    return sum(d in cells or (len(d) >= 6 and d in text) for d in details)
