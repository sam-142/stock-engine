# Roadmap

This tool estimates what customers wanted when sizes sold out, then recommends how many of each size to buy for a new launch. The engine is C++; the data work is Python and SQL.

The first version is six working days. Each day ends with something that can be checked.

| Day | Stage | What exists at the end |
| --- | --- | --- |
| Before 1 | Questions for the shop | Stock bought, unit costs and sold-out times, or a decision to go on without them |
| 1 | Import | Export parsed correctly, customer details removed |
| 2 | Import | Clean tables in PostgreSQL, totals matching the export |
| 3 | Engine | Launch simulator and size speeds |
| 4 | Engine | Demand forecast for a launch |
| 5 | Engine | Stock recommendation, checked against every possible plan |
| 6 | Scores | Error results, a stock report and a one-page note |
| +2 | Optional | August launch replayed minute by minute |

## Before day 1: ask the shop

Ask now, because the answers can take days to arrive. Days 1 to 5 can go ahead without them.

- [ ] How many of each size were bought for each launch?
- [ ] What did each item cost?
- [ ] When did each size sell out, and were any restocked partway through a launch?
- [ ] Are they happy for sales totals to appear in a public repo?

What the answers change:

| Answer | Effect |
| --- | --- |
| August tees did sell out | Size speeds stand. Replace last-sale times with the real sold-out times. |
| August tees did not sell out | Speeds move towards plain sales totals. The two August results become exact, which gives two more real forecast tests. |
| No answer by day 6 | Report results both ways, and label the sold-out times as an assumption. |

Real costs and stock counts stay out of the repo, like the raw export.

## Days 1 and 2: import

**Day 1: read the export safely**

- [x] Add a `.gitignore` covering `private/` **before** the export goes anywhere near this folder. The repo is public.
- [x] Write a small made-up export with the same columns, including orders with several items. Tests and CI use this, never the real file.
- [x] Parse the export, handling the shorter rows used by orders with several items.
- [x] Drop names, emails, phone numbers and addresses as the file is read, so they never reach the database.
- [x] Decide how refunded and cancelled orders count, and write the rule down. They count as sales; see the README.

**Day 2: store and check it**

- [x] Run PostgreSQL in Docker with a `compose.yaml`.
- [x] Create tables for launches, products, orders and items.
- [x] Write the checks below as automated tests.
- [x] Export one plain sales file for the engine (launch, product, size, minutes since launch). The C++ then needs no database driver.

**Done when:**

- The export gives 406 orders and 465 items.
- Without the founder's test order, the launches hold 93, 154 and 217 items.
- A search of every table finds no customer details.

**Status:** done, and checked by the tests.

## Days 3 to 5: engine

Write each part from a blank file, then compare it with the earlier test version. Write a plain Python version of each step alongside it, and have the tests compare the two.

**Day 3: simulator and size speeds**

- [x] Set up CMake, a test runner and CI.
- [x] Build the launch simulator first. It knows the true demand, so it can test everything after it.
- [x] Write `size_speeds`.
- [x] Test the edge cases: a size that never sells out, a size a product doesn't come in, and two sales in the same minute.

**Done when:** speeds recover the true sizes on large simulated launches, and August gives about 15% XS, 24% S, 32% M, 21% L and 7% XL.

**Status:** done. Two things to carry forward:

- The design's `size_speeds` gave XS and XL 50% each for products that don't come in those sizes. This version leaves such sizes out.
- The design's figures for all launches together only appear if August's tees sold out and May's and June's did not. That assumption is now set in `config/launches.csv`.

**Day 4: learn and imagine**

- [x] Write `log_exactly` and `log_at_least`. The design doesn't name the distribution; a negative binomial fits its "typical size plus randomness" description.
- [x] Write `learn` with 200,000 weighted guesses.
- [x] Generate 100,000 possible launches and split each one by size speed.
- [x] Fix the random seed so runs can be repeated.

**Done when:** predicting each tee result from the ones before it gives middle values near 85, 81, 80 and 81. A clear mismatch means finding out why, not tuning until it fits.

**Status:** done. The middle values are 85, 81, 79 and 81. Three things to carry forward:

- The design's numbers match a negative binomial with a starting guess of about 50 per design. Neither was written down before; both are now in `forecast.hpp`.
- The done-when check above lets a design learn from another in the same launch, which a real forecast couldn't do. Use `backtest` as it runs by default, with earlier launches only, for the day 6 scores.
- Size speeds are treated as exact, so ranges for single sizes are a little too narrow.

**Day 5: buy**

- [ ] Write `best_buy` with the priority queue.
- [ ] Check it against every possible plan on 500 small random cases.
- [ ] Run the simulations on several threads, and record times for one thread and for many.

**Done when:** all 500 cases match, and the C++ and Python versions agree.

**Known limit:** taking the best next item is only guaranteed to be the best plan when every item costs the same. If products with different costs share one budget, this step needs a different method.

## Day 6: honest scores

Write down the starting guess and the scoring rules before looking at any results.

- [ ] **Sizes:** compare the errors from speed and from sales totals across several stock mixes, including those where totals win.
- [ ] **Forecasts:** compare each one with "same as last launch". If the tool doesn't win, say so.
- [ ] **Report:** a Python script that shows the recommended stock with its likely range, never a single number alone.
- [ ] **Note:** one page on what was found and what the data can't show.
- [ ] **README:** what the tool does, how to run it on the made-up export, and the main results.

**Results to compare with, from the test version:**

| Simulated stock | Wrong size, using totals | Wrong size, using speed |
| --- | --- | --- |
| Uneven, three designs | 17% | 9% |
| Uneven, ten designs | 17% | about 5% |
| Already matched demand | 1% | 8% |

**Done when:** someone else can clone the repo, run one command on the made-up export and get a stock report.

**That is version 1.**

## If time runs short

Cut in this order:

1. Multiple threads. One thread is already fast enough to use.
2. Report styling. A plain table will do.

Never cut the privacy checks, the comparison with "same as last launch", or the cases where totals win.

## Optional: launch replay (2 days)

- [ ] Play the August launch back minute by minute.
- [ ] Update the restock advice as orders arrive.
- [ ] Show the range narrowing over time. Early sales alone are a poor guide: June's first hour pointed to 183 tees, and 154 sold.

## Later: pricing

UK prices never changed, so these orders can't show the best price. Two steps come first:

1. Test a pricing method on [Online Retail II](https://archive.ics.uci.edu/dataset/502/online+retail+ii), where prices do change.
2. Run a price test at a launch, with random 0% or 25% codes. It needs about 1,300 people per group if 5% normally buy.

## Not planned

Neural networks, dashboards, Kafka, Kubernetes and live Shopify syncing. Three launches don't need them.
