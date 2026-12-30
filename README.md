# stock-engine

Works out which sizes customers wanted when some had sold out, so the next launch can be stocked better. The data work is Python and PostgreSQL; the engine is C++.

So far it imports a Shopify order export and measures how fast each size sells while it is in stock. Forecasting and stock recommendations come next: see the [roadmap](ROADMAP.md).

## Run it

You need Docker, [uv](https://docs.astral.sh/uv/), CMake and a C++20 compiler. This uses a made-up export:

```sh
docker compose up -d --wait
cmake -S engine -B build && cmake --build build
uv run python -m pipeline examples/made_up_export.csv --out build/example
build/stock_engine speeds build/example --launch 2025-08 --kind tee
```

`share_of_sales` is each size's share of what sold. `share_by_speed` compares each sale only with the sizes still in stock at that moment, so a size isn't marked down for running out.

Run the tests with `uv run pytest` and `ctest --test-dir build`.

## Rules the numbers depend on

- **Launches** are listed in [config/launches.csv](config/launches.csv). An order belongs to the latest launch already open. Orders placed before the first launch are tests and are left out.
- **Sold-out times are assumed.** For the product kinds under `assumed_sold_out`, each size's last sale stands in for the minute it ran out. Everything else is treated as never selling out.
- **Refunded and cancelled orders count as sales.** The customer wanted the item, and it left the stock on sale at that moment.
- **Customer details are dropped as the export is read.** They never reach the database. Real exports belong in `private/`, which Git ignores.
