"""Write examples/made_up_export.csv: invented orders in the same awkward layout as the real one.

    uv run python tests/make_example_export.py

Nothing in it comes from the real export. The people, products and sales are invented.
"""

import csv
import random
from datetime import datetime, timedelta, timezone
from pathlib import Path

HEADER = (
    "Name,Email,Financial Status,Paid at,Fulfillment Status,Fulfilled at,Accepts Marketing,"
    "Currency,Subtotal,Shipping,Taxes,Total,Discount Code,Discount Amount,Shipping Method,"
    "Created at,Lineitem quantity,Lineitem name,Lineitem price,Lineitem compare at price,"
    "Lineitem sku,Lineitem requires shipping,Lineitem taxable,Lineitem fulfillment status,"
    "Billing Name,Billing Street,Billing Address1,Billing Address2,Billing Company,Billing City,"
    "Billing Zip,Billing Province,Billing Country,Billing Phone,Shipping Name,Shipping Street,"
    "Shipping Address1,Shipping Address2,Shipping Company,Shipping City,Shipping Zip,"
    "Shipping Province,Shipping Country,Shipping Phone,Notes,Note Attributes,Cancelled at,"
    "Payment Method,Payment Reference,Refunded Amount,Vendor,Outstanding Balance,Employee,"
    "Location,Device ID,Id,Tags,Risk Level,Source,Lineitem discount,Tax 1 Name,Tax 1 Value,"
    "Tax 2 Name,Tax 2 Value,Tax 3 Name,Tax 3 Value,Tax 4 Name,Tax 4 Value,Tax 5 Name,Tax 5 Value,"
    "Phone,Receipt Number,Duties,Billing Province Name,Shipping Province Name,Payment ID,"
    "Payment Terms Name,Next Payment Due At,Payment References"
).split(",")

BST = timezone(timedelta(hours=1))
SIZES, WANTED = ("XS", "S", "M", "L", "XL"), (15, 25, 30, 20, 10)
STOCK = {"XS": 9, "S": 7, "M": 7, "L": 5, "XL": 2}  # per design and colour, August only
LAUNCHES = [
    (datetime(2025, 5, 17, 16, tzinfo=BST), 45, ["Comet tee"]),
    (datetime(2025, 6, 7, 19, tzinfo=BST), 60, ["Comet tee", "Meteor tee"]),
    (datetime(2025, 8, 25, 20, tzinfo=BST), 110, ["Comet tee", "Meteor tee", "Orbit shorts"]),
]


def rows_for(number, when, items, refunded, width, extra_width):
    """One full row for the order's first item, then a short row for each extra item."""
    stamp = when.strftime("%Y-%m-%d %H:%M:%S %z")
    name, email = f"Testname{number} Examplesurname", f"customer{number}@example.com"
    street, phone, reference = f"{number} Placeholder Street", "+447700900123", f"ref{number}made0up"
    subtotal = sum(quantity * price for _, quantity, price in items)
    product, quantity, price = items[0]
    value = {
        "Name": f"#{number}", "Email": email, "Financial Status": "refunded" if refunded else "paid",
        "Paid at": stamp, "Fulfillment Status": "fulfilled", "Fulfilled at": stamp,
        "Accepts Marketing": "yes", "Currency": "GBP", "Subtotal": f"{subtotal}.00",
        "Shipping": "2.99", "Taxes": "0.00", "Total": f"{subtotal + 2}.99", "Discount Amount": "0.00",
        "Shipping Method": "Standard", "Created at": stamp, "Lineitem quantity": quantity,
        "Lineitem name": product, "Lineitem price": f"{price}.00", "Lineitem requires shipping": "true",
        "Lineitem taxable": "true", "Lineitem fulfillment status": "fulfilled",
        "Payment Method": "Shopify Payments", "Payment Reference": reference,
        "Refunded Amount": f"{subtotal + 2}.99" if refunded else "0.00", "Vendor": "Example Shop",
        "Outstanding Balance": "0.00", "Id": 9000000 + number, "Risk Level": "Low", "Source": "web",
        "Lineitem discount": "0.00",
    }
    for side in ("Billing", "Shipping"):
        value |= {f"{side} Name": name, f"{side} Street": street, f"{side} Address1": street,
                  f"{side} City": "Exampletown", f"{side} Zip": "ZZ99 9ZZ", f"{side} Country": "GB",
                  f"{side} Phone": phone}
    if width == 79:
        value |= {"Phone": phone, "Payment ID": reference, "Payment References": reference}
    row = [value.get(column, "") for column in HEADER]
    if width == 67:  # blanks dropped, so the end no longer lines up with the header
        row = row[:60] + ["paid", "", "", reference, "", "", reference]
    yield row

    for product, quantity, price in items[1:]:
        extra = [f"#{number}", email, "paid", stamp, quantity, product, f"{price}.00", "", "",
                 "true", "true", "fulfilled", "paid", "paid", "Example Shop"]
        extra += [""] * 8 + ["0.00"] + [""] * (extra_width - 24)
        extra[24 if extra_width == 31 else 34] = "paid" if extra_width == 31 else phone
        yield extra


def main():
    rng = random.Random(1)
    # The owner's own test order, a few hours before the first launch.
    orders = [(LAUNCHES[0][0] - timedelta(hours=3), [("Comet tee - Black / M", 1, 20)])]
    for opened_at, customers, designs in LAUNCHES:
        stock = {}
        for minute in sorted(rng.lognormvariate(5.2, 2.3) for _ in range(customers)):
            basket = {}
            for _ in range(rng.choices((1, 2), (85, 15))[0]):
                design = rng.choice(designs)
                size = rng.choices(SIZES, WANTED)[0]
                if design.endswith("shorts"):
                    product, price = f"{design} - {size}", 35
                    if size in ("XS", "XL"):
                        continue
                else:
                    colour = rng.choice(("Black", "White"))
                    product, price = f"{design} - {colour} / {size}", 20
                    if len(designs) == 3:
                        left = stock.setdefault(product, STOCK[size])
                        if left == 0:
                            continue
                        stock[product] -= 1
                basket[product, price] = basket.get((product, price), 0) + 1
            if basket:
                when = opened_at + timedelta(seconds=round(min(minute, 14 * 1440) * 60))
                orders.append((when, [(p, quantity, price) for (p, price), quantity in basket.items()]))

    rows = []
    for number, (when, items) in enumerate(orders, start=1001):
        width, extra_width = rng.choice(((67, 31), (67, 31), (67, 31), (79, 43)))
        rows.append(list(rows_for(number, when, items, number % 60 == 0, width, extra_width)))
    path = Path(__file__).parent.parent / "examples" / "made_up_export.csv"
    with open(path, "w", newline="") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(HEADER)
        writer.writerows(row for order in reversed(rows) for row in order)  # newest first


if __name__ == "__main__":
    main()
