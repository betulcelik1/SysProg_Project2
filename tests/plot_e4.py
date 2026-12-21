import os
import matplotlib.pyplot as plt

# E4 mean real time (s) from 20 MiB random-data benchmark (3 runs each, WSL2 Ubuntu 26.04.1 LTS)
buf_labels = ["1 B / char", "128 B", "1 KiB", "8 KiB", "64 KiB"]
x = list(range(len(buf_labels)))

syscall_real = [7.703, 0.067, 0.017, 0.003, 0.003]
stdio_real = [0.047, 0.010, 0.003, 0.007, 0.003]

plt.figure(figsize=(8, 4.8))
plt.plot(x, syscall_real, marker="o", linewidth=2.2, label="System call (read/write)")
plt.plot(x, stdio_real, marker="s", linewidth=2.2, label="stdio (fgetc/fputc & fread/fwrite)")

sys_offsets = [(0, 10), (14, 6), (0, 10), (0, -15), (0, -15)]
stdio_offsets = [(0, -15), (0, -15), (0, -15), (0, 10), (0, 10)]

for xi, yi, off in zip(x, syscall_real, sys_offsets):
    plt.annotate(f"{yi:.3f}s", (xi, yi), textcoords="offset points", xytext=off, ha="center", fontsize=8.5)
for xi, yi, off in zip(x, stdio_real, stdio_offsets):
    plt.annotate(f"{yi:.3f}s", (xi, yi), textcoords="offset points", xytext=off, ha="center", fontsize=8.5)

plt.yscale("log")
plt.ylim(0.001, 25)
plt.xticks(x, buf_labels)
plt.xlabel("Buffer Size")
plt.ylabel("Mean Real Time (s) [log scale]")
plt.title("E4: 20 MiB File Copy Performance (System Call vs. stdio)")
plt.grid(True, which="both", linestyle="--", alpha=0.4)
plt.legend()
plt.tight_layout()

os.makedirs("doc", exist_ok=True)
out_path = "doc/e4_benchmark.png"
plt.savefig(out_path, dpi=200)
print(f"Saved chart to {out_path}")
