import json, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
r = json.load(open("results/results.json"))
names = {"1": "Ascon-AEAD128 (ref C)", "2": "Ascon-AEAD128 (ARMv7-M opt.)", "3": "AES-128-GCM", "4": "ChaCha20-Poly1305"}
cols = {"1": "#7aa6d8", "2": "#1f5fa8", "3": "#c0392b", "4": "#2e8b57"}
marks = {"1": "o", "2": "s", "3": "^", "4": "D"}
sizes = [16, 32, 64, 256, 1024]
plt.rcParams.update({"font.family": "serif", "font.size": 10})

fig, ax = plt.subplots(figsize=(6, 3.8))
for a in "1234":
    ax.plot(sizes, [r["perf"][f"{a}_0_{n}"] / n for n in sizes], marker=marks[a], color=cols[a], label=names[a])
ax.set_xscale("log", base=2); ax.set_xticks(sizes); ax.set_xticklabels(sizes)
ax.set_xlabel("Plaintext length (bytes), 16-byte associated data")
ax.set_ylabel("Executed instructions per byte")
ax.grid(alpha=0.3); ax.legend(frameon=False, fontsize=8.5)
fig.tight_layout(); fig.savefig("results/fig1_insn_per_byte.png", dpi=200)

fig, ax = plt.subplots(figsize=(6, 3.4))
opts = ["-O0", "-O1", "-O2", "-O3", "-Os"]
w = 0.2
for i, a in enumerate("1234"):
    ax.bar([j + (i - 1.5) * w for j in range(len(opts))], [r["size"][f"{a}{o}"]["text"] / 1024 for o in opts],
           w, color=cols[a], label=names[a])
ax.set_xticks(range(len(opts))); ax.set_xticklabels(opts)
ax.set_ylabel("Added flash (.text), KiB"); ax.set_xlabel("GCC optimization level")
ax.grid(axis="y", alpha=0.3); ax.legend(frameon=False, fontsize=8.5)
fig.tight_layout(); fig.savefig("results/fig2_code_size.png", dpi=200)
print("ok")
