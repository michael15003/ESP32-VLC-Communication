"""重算歷史紀錄，或分析單次 Phase 2-2 監聽檔。"""
import argparse
from pathlib import Path
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib import font_manager

root = Path(__file__).resolve().parents[1] / "experiments"
font = Path("C:/Windows/Fonts/kaiu.ttf")
if font.exists():
    font_manager.fontManager.addfont(font)
    plt.rcParams["font.family"] = font_manager.FontProperties(fname=font).get_name()
plt.rcParams["axes.unicode_minus"] = False


def baseline():
    light = pd.read_csv(root / "raw_data/phase1.csv").set_index("condition")
    raw = pd.read_csv(root / "raw_data/phase2_1.csv")
    valid = raw.loc[raw.complete == 1]
    err = valid.duration_ms - valid.nominal_ms
    summary = dict(led_delta=light.adc["LED OFF"] - light.adc["LED ON"],
                   n=len(valid), mean_ms=valid.duration_ms.mean(),
                   error_pct=np.mean(err / valid.nominal_ms * 100),
                   sample_sd_ms=valid.duration_ms.std(ddof=1))
    out = root / "processed_data"
    out.mkdir(exist_ok=True)
    pd.DataFrame([summary]).to_csv(out / "baseline.csv", index=False, float_format="%.4f")
    fig, ax = plt.subplots(figsize=(9, 3.5), layout="constrained")
    ax.axhspan(3900, 4000, color="#e1ebef")
    for y in [3900, 4000]:
        ax.axhline(y, lw=1, color="#577783", ls="--")
    for bit, color, marker in [(0, "#1c506d", "o"), (1, "#bb4626", "s")]:
        sub = raw[raw.rx_bit == bit]
        ax.scatter(sub.event, sub.adc_avg, s=58, color=color, marker=marker, label=f"RX = {bit}")
        for x, y in zip(sub.event, sub.adc_avg):
            ax.text(x, y+15, f"{y:g}", ha="center", color=color, fontsize=11)
    ax.text(4.5, 3950, "遲滯區間 3900 至 4000", ha="center", va="center", fontsize=12)
    ax.set(xlabel="狀態切換紀錄序號", ylabel="ADC 區塊平均值", ylim=(3750, 4160), xlim=(0.5, 8.5))
    ax.legend(loc="center left", bbox_to_anchor=(1, 0.5))
    ax.spines[["top", "right"]].set_visible(False)
    (root / "charts").mkdir(exist_ok=True)
    fig.savefig(root / "charts/phase2_1.png", dpi=200)
    plt.close(fig)
    return summary


def capture(path):
    frame = pd.read_csv(path)
    counts = frame.packet_status.value_counts().to_dict()
    if frame.adc_avg.notna().any():
        fig, ax = plt.subplots(figsize=(9, 4), layout="constrained")
        points = frame.dropna(subset=["adc_avg"])
        ax.scatter(points.device_ms, points.adc_avg, s=10)
        if "threshold" in points:
            pair = points.threshold.astype(str).str.extract(r"^(\d+)/(\d+)$").astype(float)
            if pair.notna().all(axis=1).any():
                ax.fill_between(points.device_ms.to_numpy(), pair[0].to_numpy(),
                                pair[1].to_numpy(), alpha=.16, label="判定門檻")
                ax.legend(loc="best")
        ax.set(xlabel="接收板時間 (ms)", ylabel="ADC 平均值")
        fig.savefig(path.with_suffix(".png"), dpi=160)
        plt.close(fig)
    return counts


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, nargs="?")
    args = parser.parse_args()
    print(capture(args.log) if args.log else baseline())
