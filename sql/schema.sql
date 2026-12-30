-- Everything here is rebuilt from the export on each import.
-- There are deliberately no columns for names, contact details or addresses.

CREATE TABLE launches (
    launch           text PRIMARY KEY,
    opened_at        timestamptz NOT NULL UNIQUE,
    assumed_sold_out text[] NOT NULL            -- kinds of product treated as sold out, e.g. {tee}
);

CREATE TABLE products (
    product_id int GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    design     text NOT NULL,
    kind       text NOT NULL,                   -- tee, polo, shorts
    colour     text NOT NULL,                   -- '' when a design has only one
    size       text NOT NULL CHECK (size IN ('XS', 'S', 'M', 'L', 'XL')),
    UNIQUE (design, colour, size)
);

CREATE TABLE orders (
    order_number int PRIMARY KEY,
    launch       text REFERENCES launches,      -- null for orders placed before the first launch: tests
    placed_at    timestamptz NOT NULL,
    refunded     boolean NOT NULL,
    cancelled    boolean NOT NULL
);

CREATE TABLE items (
    order_number int REFERENCES orders,
    line         int,
    product_id   int NOT NULL REFERENCES products,
    quantity     int NOT NULL CHECK (quantity > 0),
    unit_price   numeric(10, 2) NOT NULL CHECK (unit_price >= 0),
    PRIMARY KEY (order_number, line)
);

-- One row per item sold in a launch. Refunded and cancelled orders count, because
-- the customer wanted the item and it left the stock on sale at that moment.
CREATE VIEW sales AS
SELECT o.launch, p.design, p.colour, p.kind, p.size,
       (extract(epoch FROM o.placed_at - l.opened_at) / 60)::float8 AS minute
FROM items i
JOIN orders o USING (order_number)
JOIN launches l USING (launch)
JOIN products p USING (product_id)
CROSS JOIN generate_series(1, i.quantity);

-- Every size a design sold in a launch, and the minute it ran out (null: it never did).
-- The last sale stands in for the real sold-out time until the shop provides one.
CREATE VIEW sizes AS
SELECT s.launch, s.design, s.colour, s.kind, s.size,
       CASE WHEN s.kind = ANY (l.assumed_sold_out) THEN max(s.minute) END AS sold_out_minute
FROM sales s
JOIN launches l USING (launch)
GROUP BY s.launch, s.design, s.colour, s.kind, s.size, l.assumed_sold_out;
