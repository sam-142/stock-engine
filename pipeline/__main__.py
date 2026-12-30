"""uv run python -m pipeline EXPORT [--out FOLDER]"""

import argparse
from pathlib import Path

from pipeline.database import connect, launch_summary, load, read_launches, write_engine_files
from pipeline.parse_export import read_export


def main() -> None:
    parser = argparse.ArgumentParser(prog="pipeline", description="Import a Shopify order export.")
    parser.add_argument("export", type=Path)
    parser.add_argument("--out", type=Path, default=Path("private/engine"),
                        help="folder for the engine's files (default: private/engine)")
    args = parser.parse_args()

    orders = read_export(args.export)
    with connect() as conn:
        load(conn, orders, read_launches())
        summary = launch_summary(conn)
        write_engine_files(conn, args.out)

    items = sum(item.quantity for order in orders for item in order.items)
    print(f"{len(orders)} orders, {items} items")
    print(f"{'launch':<10}{'items':>7}{'1st hour':>10}{'24 hours':>10}")
    for launch, sold, hour, day in summary:
        print(f"{launch:<10}{sold:>7}{hour:>10}{day:>10}")
    print(f"{items - sum(row[1] for row in summary)} test item(s) left out")
    print(f"Engine files: {args.out}")


if __name__ == "__main__":
    main()
