from pathlib import Path
import matplotlib.pyplot as plt
import numpy as np

data = np.loadtxt("latencies.csv", delimiter=",", skiprows=1)
p50, p99, p999 = np.percentile(data, [50, 99, 99.9])

Path("results").mkdir(exist_ok=True)
fig, ax = plt.subplots(figsize=(8, 4.5))
clipped = np.clip(data, 0, p999 * 1.5)
ax.hist(clipped, bins=80, color="#2563eb", alpha=0.85, edgecolor="none")
for val, label, color in [(p50, f"p50: {p50:.0f} ns", "#16a34a"),
                          (p99, f"p99: {p99:.0f} ns", "#d97706"),
                          (p999, f"p99.9: {p999:.0f} ns", "#dc2626")]:
    ax.axvline(val, color=color, linestyle="--", linewidth=1.8, label=label)

ax.set_title("tickcore: NASDAQ ITCH 5.0 Decode + Risk + LOB Match Latency (100k events)")
ax.set_xlabel("Latency (nanoseconds)")
ax.set_ylabel("Event Count")
ax.legend()
ax.grid(alpha=0.25)
fig.tight_layout()
fig.savefig("results/latency.png", dpi=160)