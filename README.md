# stock-engine

Works out which sizes customers wanted when some had sold out, so the next launch can be stocked better. The data work is Python and PostgreSQL; the engine is C++.

So far it imports a Shopify order export, measures how fast each size sells while it is in stock, and forecasts demand for a new design. Stock recommendations come next: see the [roadmap](ROADMAP.md).

## Run it

You need Docker, [uv](https://docs.astral.sh/uv/), CMake and a C++20 compiler. This uses a made-up export:

```sh
docker compose up -d --wait
cmake -S engine -B build && cmake --build build
uv run python -m pipeline examples/made_up_export.csv --out build/example
build/stock_engine speeds build/example --launch 2025-08 --kind tee
build/stock_engine forecast build/example --kind tee
build/stock_engine backtest build/example --kind tee
```

`share_of_sales` is each size's share of what sold. `share_by_speed` compares each sale only with the sizes still in stock at that moment, so a size isn't marked down for running out.

`forecast` gives a low, middle and high figure for one new design, all colours together. Demand should land between low and high about 80% of the time. `backtest` forecasts each past result using only earlier launches, to show how well that works.

Run the tests with `uv run pytest` and `ctest --test-dir build --parallel 4`.

## Rules the numbers depend on

- **Launches** are listed in [config/launches.csv](config/launches.csv). An order belongs to the latest launch already open. Orders placed before the first launch are tests and are left out.
- **Sold-out times are assumed.** For the product kinds under `assumed_sold_out`, each size's last sale stands in for the minute it ran out. Everything else is treated as never selling out.
- **Forecasts start from a guess.** Before any results, a design is expected to sell about 50, with a very wide range. It is set in [forecast.hpp](engine/src/forecast.hpp), and matters less as results come in.
- **A design counts as sold out if any of its sizes ran out.** Its total is then treated as "at least this many".
- **Size speeds are treated as exact in forecasts,** so the ranges for single sizes are a little too narrow.
- **Refunded and cancelled orders count as sales.** The customer wanted the item, and it left the stock on sale at that moment.
- **Customer details are dropped as the export is read.** They never reach the database. Real exports belong in `private/`, which Git ignores.
