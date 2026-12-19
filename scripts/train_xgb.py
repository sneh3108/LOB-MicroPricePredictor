#!/usr/bin/env python3
"""Chronological binary XGBoost training: up vs down, excluding neutral moves.

Labels use the first observed book at/after t+horizon. Walk-forward splits are
chronological and purge training labels whose target timestamps overlap test.
"""
import argparse, json
from pathlib import Path
import numpy as np
import pandas as pd
from sklearn.metrics import accuracy_score, precision_score, recall_score, roc_auc_score
from xgboost import XGBClassifier

FEATURES = [f"f{i}" for i in range(22)]

def build_dataset(df, horizon_ms, threshold_bps):
    df = df.sort_values("timestamp_ns").drop_duplicates("timestamp_ns").reset_index(drop=True)
    ts = df.timestamp_ns.to_numpy(dtype=np.int64)
    mid = df.mid.to_numpy(dtype=np.float64)
    target_idx = np.searchsorted(ts, ts + horizon_ms * 1_000_000, side="left")
    valid = target_idx < len(df)
    rows = np.flatnonzero(valid)
    future_ret = (mid[target_idx[rows]] / mid[rows] - 1.0) * 10000.0
    # 1=up, 0=down; neutral observations are excluded instead of mislabeled down.
    directional = np.abs(future_ret) >= threshold_bps
    rows = rows[directional]
    labels = (future_ret[directional] > 0).astype(np.int32)
    X = df.loc[rows, FEATURES].replace([np.inf, -np.inf], np.nan).fillna(0).to_numpy(np.float32)
    return df.iloc[rows].reset_index(drop=True), X, labels

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--input", required=True)
    ap.add_argument("--horizon-ms", type=int, default=100)
    ap.add_argument("--threshold-bps", type=float, default=0.5)
    ap.add_argument("--output", default="models")
    ap.add_argument("--splits", type=int, default=4)
    args = ap.parse_args()
    if args.horizon_ms <= 0 or args.splits < 1:
        raise SystemExit("horizon-ms and splits must be positive")
    raw = pd.read_csv(args.input)
    df, X, y = build_dataset(raw, args.horizon_ms, args.threshold_bps)
    n = len(X)
    if n < 1000: raise SystemExit(f"Only {n} directional samples; need at least 1,000")
    if len(np.unique(y)) != 2: raise SystemExit("Training data must contain both up and down labels")
    times = df.timestamp_ns.to_numpy(dtype=np.int64)
    # First half is initial training; later blocks are sequential test windows.
    boundaries = np.linspace(n // 2, n, args.splits + 1, dtype=int)
    scores = []
    def make_model():
        return XGBClassifier(n_estimators=300, max_depth=4, learning_rate=0.04,
            subsample=0.85, colsample_bytree=0.9, reg_lambda=2.0,
            objective="binary:logistic", eval_metric="logloss", n_jobs=4,
            random_state=7)
    for fold in range(args.splits):
        test_start, test_end = boundaries[fold], boundaries[fold + 1]
        if test_end - test_start < 20: continue
        test_start_time = times[test_start]
        # Purge any training sample whose label endpoint can reach the test period.
        train_mask = times[:test_start] + args.horizon_ms * 1_000_000 < test_start_time
        train_idx = np.flatnonzero(train_mask)
        if len(train_idx) < 100 or len(np.unique(y[train_idx])) != 2: continue
        model = make_model(); model.fit(X[train_idx], y[train_idx])
        prob = model.predict_proba(X[test_start:test_end])[:, 1]
        pred = (prob >= 0.5).astype(np.int32)
        yt = y[test_start:test_end]
        item = {"fold": fold + 1, "train_rows": int(len(train_idx)), "test_rows": int(len(yt)),
                "accuracy": float(accuracy_score(yt, pred)),
                "precision_up": float(precision_score(yt, pred, zero_division=0)),
                "recall_up": float(recall_score(yt, pred, zero_division=0))}
        if len(np.unique(yt)) == 2: item["roc_auc"] = float(roc_auc_score(yt, prob))
        scores.append(item)
    # Final model excludes the final horizon interval, whose labels are right-censored.
    cutoff = times[-1] - args.horizon_ms * 1_000_000
    final_idx = np.flatnonzero(times < cutoff)
    if len(final_idx) < 100 or len(np.unique(y[final_idx])) != 2:
        raise SystemExit("Not enough balanced, non-censored rows for final fit")
    model = make_model(); model.fit(X[final_idx], y[final_idx])
    out = Path(args.output); out.mkdir(parents=True, exist_ok=True)
    model.save_model(out / "model.json")
    onnx_status = "not_exported"
    try:
        from onnxmltools import convert_xgboost
        from onnxmltools.convert.common.data_types import FloatTensorType
        onx = convert_xgboost(model.get_booster(),
            initial_types=[("features", FloatTensorType([None, len(FEATURES)]))],
            target_opset=15, options={id(model): {"zipmap": False}})
        (out / "model.onnx").write_bytes(onx.SerializeToString())
        onnx_status = "exported"
    except Exception as exc:
        print(f"ONNX export unavailable: {exc}")
    metadata = {"features": FEATURES, "horizon_ms": args.horizon_ms,
        "threshold_bps": args.threshold_bps, "label_encoding": {"0": "down", "1": "up"},
        "neutral_rows_excluded": True, "walk_forward": scores,
        "training_rows": int(len(final_idx)), "dataset_rows": n, "onnx_status": onnx_status}
    (out / "metadata.json").write_text(json.dumps(metadata, indent=2))
    print(json.dumps(metadata, indent=2))
if __name__ == "__main__": main()
