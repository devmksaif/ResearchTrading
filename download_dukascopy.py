"""
Download high-quality historical forex data from Dukascopy (free, no account needed).
Downloads 6 months of 5-minute candles for all major forex pairs.
Includes data quality checks, gap detection, retry logic, and validation reports.

C2 fix: Now downloads both BID and ASK data for realistic fill prices.
Long entries execute at ASK, short entries at BID.
Long exits execute at BID, short exits at ASK.

Usage:
    python download_dukascopy.py
    python download_dukascopy.py --months 6
    python download_dukascopy.py --years 8
    python download_dukascopy.py --years 8 --out-dir data/dukascopy
    python3.10 download_dukascopy.py --years 8 --workers 8
"""

import sys
import os
import time
import logging
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from datetime import datetime, timedelta
from typing import Optional

import pandas as pd
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

from dukascopy_python import fetch, INTERVAL_MIN_5, OFFER_SIDE_BID, OFFER_SIDE_ASK

# ─── Logging ──────────────────────────────────────────────────────────────────
logging.basicConfig(
    level=logging.INFO,
    format="%(asctime)s  %(levelname)-8s  %(message)s",
    datefmt="%H:%M:%S",
)
log = logging.getLogger("dukascopy")

# ─── All major forex pairs ─────────────────────────────────────────────────────
PAIRS: dict[str, str] = {
    # Majors (USD pairs)
    "EURUSD": "EUR/USD",
    "GBPUSD": "GBP/USD",
    "USDJPY": "USD/JPY",
    "USDCHF": "USD/CHF",
    "USDCAD": "USD/CAD",
    "AUDUSD": "AUD/USD",
    "NZDUSD": "NZD/USD",
    # Minor / cross pairs
    "EURJPY": "EUR/JPY",
    "EURCHF": "EUR/CHF",
    "EURCAD": "EUR/CAD",
    "EURAUD": "EUR/AUD",
    "GBPJPY": "GBP/JPY",
    "GBPAUD": "GBP/AUD",
    "AUDJPY": "AUD/JPY",
    "AUDCAD": "AUD/CAD",
    "AUDCHF": "AUD/CHF",
    "AUDNZD": "AUD/NZD",
    "NZDJPY": "NZD/JPY",
}

# Expected 5-min candles per weekday (288 = 24h × 12 per hour)
CANDLES_PER_WEEKDAY = 288
# Acceptable data completeness (weekdays only, forex is ~24h Mon–Fri)
MIN_COMPLETENESS = 0.90  # 90 % of expected weekday candles
# Max retry attempts per pair
MAX_RETRIES = 3
RETRY_DELAY = 5  # seconds


# ─── Quality helpers ───────────────────────────────────────────────────────────


def count_expected_candles(start: datetime, end: datetime) -> int:
    """Estimate expected 5-min candles for the period (Mon 00:00 – Fri 23:55 UTC)."""
    if end <= start:
        return 0
    # Total 5-min bars in the span
    total_minutes = int((end - start).total_seconds() / 60)
    total_bars = total_minutes // 5

    # Estimate how many of those bars fall on weekends and subtract them.
    days = (end.date() - start.date()).days
    if days <= 0:
        return total_bars

    full_weeks, extra_days = divmod(days, 7)
    weekend_bars = full_weeks * 2 * CANDLES_PER_WEEKDAY  # 2 weekend days per week

    start_dow = start.weekday()  # Mon=0 … Sun=6
    for i in range(extra_days):
        dow = (start_dow + i) % 7
        if dow >= 5:  # Sat/Sun
            weekend_bars += CANDLES_PER_WEEKDAY

    return max(0, total_bars - weekend_bars)


def detect_gaps(df: pd.DataFrame, threshold_minutes: int = 30) -> pd.DataFrame:
    """Return a DataFrame listing gaps larger than threshold_minutes."""
    ts = pd.to_datetime(df["timestamp"]).sort_values().reset_index(drop=True)
    delta = ts.diff().dt.total_seconds() / 60  # minutes
    gaps = delta[delta > threshold_minutes].reset_index()
    gaps.columns = ["idx", "gap_minutes"]
    gaps["gap_start"] = ts.iloc[gaps["idx"].values - 1].values
    gaps["gap_end"] = ts.iloc[gaps["idx"].values].values
    # Ignore weekend gaps (Fri close → Mon open ≈ 2880 min)
    gaps = gaps[gaps["gap_minutes"] < 2880].reset_index(drop=True)
    return gaps[["gap_start", "gap_end", "gap_minutes"]]


def validate_ohlcv(df: pd.DataFrame) -> list[str]:
    """Run OHLCV sanity checks. Returns list of warning strings."""
    warnings: list[str] = []

    # High >= Low
    bad_hl = (df["high"] < df["low"]).sum()
    if bad_hl:
        warnings.append(f"{bad_hl} rows where high < low")

    # High >= Open and Close
    bad_high = ((df["high"] < df["open"]) | (df["high"] < df["close"])).sum()
    if bad_high:
        warnings.append(f"{bad_high} rows where high < open or close")

    # Low <= Open and Close
    bad_low = ((df["low"] > df["open"]) | (df["low"] > df["close"])).sum()
    if bad_low:
        warnings.append(f"{bad_low} rows where low > open or close")

    # No zero / NaN prices
    price_cols = ["open", "high", "low", "close"]
    nan_count = df[price_cols].isnull().any(axis=1).sum()
    if nan_count:
        warnings.append(f"{nan_count} rows with NaN prices")

    zero_count = (df[price_cols] == 0).any(axis=1).sum()
    if zero_count:
        warnings.append(f"{zero_count} rows with zero prices")

    # Extreme candle body (> 5 % of price in one 5-min bar)
    body_pct = ((df["close"] - df["open"]).abs() / df["open"]).replace(
        [np.inf, -np.inf], np.nan
    )
    outliers = (body_pct > 0.05).sum()
    if outliers:
        warnings.append(
            f"{outliers} candles with >5 % body (possible flash-crash or bad data)"
        )

    # Duplicate timestamps
    dup = df["timestamp"].duplicated().sum()
    if dup:
        warnings.append(f"{dup} duplicate timestamps")

    return warnings


def clean_dataframe(df: pd.DataFrame) -> pd.DataFrame:
    """Remove duplicates, sort, and enforce dtypes."""
    df = df.copy()
    df["timestamp"] = pd.to_datetime(df["timestamp"])
    df = df.drop_duplicates(subset=["timestamp"])
    df = df.sort_values("timestamp").reset_index(drop=True)

    for col in ["open", "high", "low", "close"]:
        df[col] = pd.to_numeric(df[col], errors="coerce")
    if "volume" in df.columns:
        df["volume"] = pd.to_numeric(df["volume"], errors="coerce").fillna(0)

    # Drop rows with any NaN price
    before = len(df)
    df = df.dropna(subset=["open", "high", "low", "close"]).reset_index(drop=True)
    dropped = before - len(df)
    if dropped:
        log.warning("   Dropped %d rows with NaN prices", dropped)

    return df


# ─── Core download ─────────────────────────────────────────────────────────────


def download_pair(
    pair_name: str,
    instrument: str,
    start: datetime,
    end: datetime,
    out_dir: str,
    train_ratio: float = 0.8,
) -> Optional[dict]:
    """
    Download, validate, and save 5-min candles for one pair.
    C2 fix: Downloads both BID and ASK data for realistic fill prices.
    Returns a quality-report dict or None on failure.
    """
    log.info("─" * 56)
    log.info("Downloading %-8s  (%s)", pair_name, instrument)
    log.info("  Period : %s  →  %s", start.date(), end.date())

    df_bid = None
    df_ask = None

    # Download BID data
    for attempt in range(1, MAX_RETRIES + 1):
        try:
            df_bid = fetch(
                instrument=instrument,
                interval=INTERVAL_MIN_5,
                offer_side=OFFER_SIDE_BID,
                start=start,
                end=end,
            )
            df_bid = df_bid.reset_index()
            break
        except Exception as exc:
            log.warning("  Attempt %d/%d failed (BID): %s", attempt, MAX_RETRIES, exc)
            if attempt < MAX_RETRIES:
                log.info("  Retrying in %ds …", RETRY_DELAY)
                time.sleep(RETRY_DELAY)
            else:
                log.error(
                    "  ❌  %s BID – giving up after %d attempts", pair_name, MAX_RETRIES
                )
                return None

    # C2 fix: Download ASK data as well
    for attempt in range(1, MAX_RETRIES + 1):
        try:
            df_ask = fetch(
                instrument=instrument,
                interval=INTERVAL_MIN_5,
                offer_side=OFFER_SIDE_ASK,
                start=start,
                end=end,
            )
            df_ask = df_ask.reset_index()
            break
        except Exception as exc:
            log.warning("  Attempt %d/%d failed (ASK): %s", attempt, MAX_RETRIES, exc)
            if attempt < MAX_RETRIES:
                log.info("  Retrying in %ds …", RETRY_DELAY)
                time.sleep(RETRY_DELAY)
            else:
                log.error(
                    "  ❌  %s ASK – giving up after %d attempts", pair_name, MAX_RETRIES
                )
                return None

    # ── Clean ──────────────────────────────────────────────────────────────────
    df_bid = clean_dataframe(df_bid)
    df_ask = clean_dataframe(df_ask)
    n_raw = len(df_bid)
    log.info("  Candles downloaded : %d (BID + ASK)", n_raw)

    # C2 fix: Compute spread and merge BID/ASK data
    if len(df_bid) == len(df_ask):
        df = df_bid.copy()
        df = df.rename(
            columns={
                "open": "open_bid",
                "high": "high_bid",
                "low": "low_bid",
                "close": "close_bid",
            }
        )
        df["open_ask"] = df_ask["open"]
        df["high_ask"] = df_ask["high"]
        df["low_ask"] = df_ask["low"]
        df["close_ask"] = df_ask["close"]

        # Compute mid-price and spread
        df["open"] = (df["open_bid"] + df["open_ask"]) / 2
        df["high"] = (df["high_bid"] + df["high_ask"]) / 2
        df["low"] = (df["low_bid"] + df["low_ask"]) / 2
        df["close"] = (df["close_bid"] + df["close_ask"]) / 2

        # Spread in pips
        pip_mult = 10000.0 if "JPY" not in pair_name else 100.0
        df["spread_pips"] = (df["close_ask"] - df["close_bid"]) * pip_mult
        log.info("  Average spread    : %.2f pips", df["spread_pips"].mean())
    else:
        log.warning(
            "  BID/ASK mismatch: %d vs %d rows, using BID only",
            len(df_bid),
            len(df_ask),
        )
        df = df_bid

    # ── Completeness ──────────────────────────────────────────────────────────
    expected = count_expected_candles(start, end)
    completeness = n_raw / expected if expected else 0
    log.info(
        "  Completeness       : %.1f %%  (%d / %d expected)",
        completeness * 100,
        n_raw,
        expected,
    )

    if completeness < MIN_COMPLETENESS:
        log.warning(
            "  ⚠️  %s completeness %.1f %% is below threshold %.0f %%",
            pair_name,
            completeness * 100,
            MIN_COMPLETENESS * 100,
        )

    # ── OHLCV validation ──────────────────────────────────────────────────────
    warn_list = validate_ohlcv(df)
    if warn_list:
        for w in warn_list:
            log.warning("  ⚠️  %s", w)
    else:
        log.info("  OHLCV checks       : ✅ all passed")

    # ── Gap detection ─────────────────────────────────────────────────────────
    gaps = detect_gaps(df, threshold_minutes=30)
    if not gaps.empty:
        log.warning("  Intra-week gaps    : %d gap(s) > 30 min", len(gaps))
        for _, row in gaps.iterrows():
            log.warning(
                "    %s → %s  (%.0f min)",
                row["gap_start"],
                row["gap_end"],
                row["gap_minutes"],
            )
    else:
        log.info("  Intra-week gaps    : ✅ none > 30 min")

    # ── Train / Test split ────────────────────────────────────────────────────
    split_idx = int(n_raw * train_ratio)
    train_df = df.iloc[:split_idx].reset_index(drop=True)
    test_df = df.iloc[split_idx:].reset_index(drop=True)

    # ── Save ──────────────────────────────────────────────────────────────────
    train_path = os.path.join(out_dir, "train", f"{pair_name}_5m.csv")
    test_path = os.path.join(out_dir, "test", f"{pair_name}_5m.csv")
    os.makedirs(os.path.dirname(train_path), exist_ok=True)
    os.makedirs(os.path.dirname(test_path), exist_ok=True)

    train_df.to_csv(train_path, index=False)
    test_df.to_csv(test_path, index=False)

    log.info(
        "  Train / Test split : %d / %d  (%.0f %% / %.0f %%)",
        len(train_df),
        len(test_df),
        train_ratio * 100,
        (1 - train_ratio) * 100,
    )
    log.info("  Saved train → %s", train_path)
    log.info("  Saved test  → %s", test_path)

    return {
        "pair": pair_name,
        "candles": n_raw,
        "completeness_pct": round(completeness * 100, 1),
        "ohlcv_warnings": warn_list,
        "intraweek_gaps": len(gaps),
        "train_candles": len(train_df),
        "test_candles": len(test_df),
        "train_path": train_path,
        "test_path": test_path,
    }


# ─── Summary report ───────────────────────────────────────────────────────────


def print_summary(reports: list[dict], out_dir: str) -> None:
    """Print a formatted summary table and save a CSV quality report."""
    print("\n" + "=" * 70)
    print("  DOWNLOAD SUMMARY")
    print("=" * 70)
    print(
        f"  {'Pair':<10} {'Candles':>9}  {'Complete':>9}  {'Gaps':>5}  {'OHLCV':>6}  {'Status'}"
    )
    print("  " + "-" * 66)

    total_candles = 0
    issues = 0
    for r in reports:
        status = "✅"
        if (
            r["completeness_pct"] < MIN_COMPLETENESS * 100
            or r["ohlcv_warnings"]
            or r["intraweek_gaps"]
        ):
            status = "⚠️"
            issues += 1
        warn_count = len(r["ohlcv_warnings"])
        print(
            f"  {r['pair']:<10} {r['candles']:>9,}  {r['completeness_pct']:>8.1f}%"
            f"  {r['intraweek_gaps']:>5}  {warn_count:>6}  {status}"
        )
        total_candles += r["candles"]

    print("  " + "-" * 66)
    print(f"  {'TOTAL':<10} {total_candles:>9,}")
    print("=" * 70)
    print(f"  Pairs with issues : {issues} / {len(reports)}")
    print(f"  Saved to          : {out_dir}/train/  and  {out_dir}/test/")
    print("=" * 70 + "\n")

    # Save quality report CSV
    report_df = pd.DataFrame(reports)
    report_path = os.path.join(out_dir, "quality_report.csv")
    report_df.to_csv(report_path, index=False)
    log.info("Quality report saved → %s", report_path)


# ─── Main ─────────────────────────────────────────────────────────────────────


def main():
    import argparse

    parser = argparse.ArgumentParser(
        description="Download Dukascopy historical forex data"
    )
    parser.add_argument(
        "--months",
        type=int,
        default=None,
        help="Months of history (overridden by --years if set)",
    )
    parser.add_argument(
        "--years",
        type=float,
        default=None,
        help="Years of history (e.g. 8 for 8 years; overrides --months)",
    )
    parser.add_argument(
        "--out-dir", type=str, default="data/dukascopy", help="Output directory"
    )
    parser.add_argument(
        "--train-ratio",
        type=float,
        default=0.8,
        help="Train split fraction (default: 0.8)",
    )
    parser.add_argument(
        "--pairs",
        nargs="+",
        default=list(PAIRS.keys()),
        choices=list(PAIRS.keys()),
        help="Subset of pairs to download (default: all)",
    )
    parser.add_argument(
        "--workers",
        type=int,
        default=6,
        metavar="N",
        help="Number of parallel download threads (default: 6)",
    )
    args = parser.parse_args()

    # Resolve months: --years takes precedence, then --months, default 6
    if args.years is not None:
        months = int(round(args.years * 12))
    elif args.months is not None:
        months = args.months
    else:
        months = 6

    end = datetime.utcnow().replace(second=0, microsecond=0)
    # Snap to last complete 5-min bar
    end -= timedelta(minutes=end.minute % 5)
    start = end - timedelta(days=months * 30)

    log.info("=" * 56)
    log.info("  Dukascopy Historical Forex Downloader")
    log.info("=" * 56)
    log.info("  Period     : %d months  (%s → %s)", months, start.date(), end.date())
    log.info("  Pairs      : %s", ", ".join(args.pairs))
    log.info("  Workers    : %d (parallel)", args.workers)
    log.info("  Train split: %.0f %%", args.train_ratio * 100)
    log.info("  Output dir : %s/", args.out_dir)
    log.info("=" * 56)

    selected_pairs = [(k, v) for k, v in PAIRS.items() if k in args.pairs]
    reports: list[dict] = []

    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        futures = {
            executor.submit(
                download_pair,
                pair_name=pair_name,
                instrument=instrument,
                start=start,
                end=end,
                out_dir=args.out_dir,
                train_ratio=args.train_ratio,
            ): pair_name
            for pair_name, instrument in selected_pairs
        }
        for future in as_completed(futures):
            pair_name = futures[future]
            try:
                result = future.result()
                if result:
                    reports.append(result)
            except Exception as exc:
                log.error("  ❌  %s – %s", pair_name, exc)

    reports.sort(key=lambda r: r["pair"])

    if reports:
        print_summary(reports, args.out_dir)
    else:
        log.error("No data was downloaded successfully.")
        sys.exit(1)


if __name__ == "__main__":
    main()
