# LOB MicroPrice Predictor

A C++20 limit-order-book research system for short-horizon BTC/USDT micro-price prediction.
It contains a Binance Spot depth-diff collector with snapshot synchronization, 22 C++
features, chronological XGBoost training, optional ONNX Runtime inference, optional
Apache Arrow IPC export, a partial-fill-aware top-of-book backtester, unit tests and a
microbenchmark.

> Research software, not a live trading system. No profitability or latency guarantee
> is made. Benchmarks must be rerun on the target machine and include the components
> relevant to the claimed measurement.

## Architecture

```text
Binance REST depth snapshot + @depth@100ms diff stream
        |  U/u sequence synchronization and gap recovery
        v
data/raw/*.csv
        |
        v
C++ CSV reader -> 5-level book -> 22 features -> features.csv
                                            |
                                            v
                                XGBoost walk-forward training
                                            |
                                       model.onnx
                                            |
                                            v
                               C++ ONNX Runtime P(up)

features.csv -> one-update-latency backtester -> fills / fees / PnL / drawdown
features.csv -> optional Apache Arrow IPC file
```

## Data format

`timestamp_ns,update_id,bid_1_px,bid_1_qty,...,bid_5_px,bid_5_qty,ask_1_px,...,ask_5_qty`

The collector obtains a REST depth snapshot, buffers WebSocket events while the snapshot
is fetched, bridges the snapshot update ID using Binance's `U`/`u` sequence rules, applies
diff updates to local price maps, and reconnects/resynchronizes after a sequence gap.
It writes a top-five snapshot after each accepted update. This is not an exchange-grade
historical feed and does not preserve every matching-engine event or queue position.

## Dependencies

- Linux, CMake >= 3.20, C++20 compiler (GCC 11+ recommended)
- Python 3.10+
- Python: `numpy pandas scikit-learn xgboost websockets onnxmltools`
- Optional C++ ONNX Runtime package for native model inference
- Optional Apache Arrow C++ package for Arrow IPC export

The core C++ project has no mandatory third-party C++ dependency.

## Build and test

```bash
sudo apt update
sudo apt install -y build-essential cmake git python3 python3-venv
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

## Collect data

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
python scripts/collect_binance.py --symbol BTCUSDT --duration 3600 \
  --out data/raw/btcusdt_l2.csv
```

## Generate features, train and backtest

```bash
./build/lob_features data/raw/btcusdt_l2.csv data/processed/features.csv
python scripts/train_xgb.py --input data/processed/features.csv \
  --horizon-ms 100 --threshold-bps 0.5 --output models
./build/lob_backtest data/processed/features.csv
```

Labels are binary direction labels: 1=up and 0=down. Moves smaller than the configured
absolute threshold are excluded as neutral. The label target is the first observed book
at or after the requested event-time horizon. Walk-forward folds are chronological and
purge training observations whose label windows overlap the test period.

## ONNX Runtime inference

Install the ONNX Runtime C++ distribution and configure:

```bash
cmake -S . -B build-onnx -DCMAKE_BUILD_TYPE=Release \
  -DLOB_ENABLE_ONNX=ON -DONNXRUNTIME_ROOT=/path/to/onnxruntime
cmake --build build-onnx -j
./build-onnx/lob_predict models/model.onnx data/processed/features.csv
```

The exported XGBoost ONNX graph uses `zipmap=False`; native inference reads the second
output (two class probabilities) and returns P(up). The model's 22 feature order is
recorded in `models/metadata.json`. The ONNX path is optional and must be validated with
the installed ONNX Runtime distribution before claiming it works on a given machine.

## Apache Arrow IPC

If Apache Arrow C++ is installed and provides its CMake package:

```bash
cmake -S . -B build-arrow -DCMAKE_BUILD_TYPE=Release -DLOB_ENABLE_ARROW=ON
cmake --build build-arrow -j
./build-arrow/lob_arrow_export data/processed/features.csv data/processed/features.arrow
```

## Backtester assumptions

The simulator consumes the previous update's signal and executes against the current
update's top-of-book snapshot (one-observation decision latency). It caps each fill to
25% of displayed top-level quantity, applies half-spread crossing, configured slippage,
and per-side fees, and can accumulate partial fills over subsequent updates. It reports
realized gross/net PnL, fees, trade count, wins and marked-to-market drawdown. It does
**not** model exchange queue priority, cancellations ahead, matching-engine latency,
market impact, hidden liquidity, or exact order acknowledgements. Treat it as a research
approximation, not a production execution simulator.

## Benchmark

```bash
./build/lob_bench 1000000
```

This measures feature computation on synthetic in-memory snapshots only. It reports average
latency and p50/p95/p99 of 1,000-snapshot batch averages. It excludes networking, parsing,
thread scheduling, backtesting and ONNX inference; these percentiles are not individual-event
latency percentiles and must not be presented as end-to-end latency claims.

## Research cautions

- A 100 ms depth feed cannot establish a 10 ms prediction result. Use higher-frequency
  event data and event-time labels for 10 ms claims.
- Evaluate directional precision, calibration, turnover, net PnL, drawdown, fill rate,
  and stability across volatility/liquidity regimes; accuracy alone is inadequate.
- Fees, spread, slippage, latency and selection bias can erase apparent predictive edge.
- Never present synthetic-data smoke-test scores as trading performance.
