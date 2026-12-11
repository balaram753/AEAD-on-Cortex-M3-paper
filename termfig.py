import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
def panel(ax, title, cmd, lines):
    ax.set_facecolor("#1e1e1e"); ax.set_xticks([]); ax.set_yticks([])
    for s in ax.spines.values(): s.set_color("#555")
    ax.set_title(title, fontsize=10, family="serif")
    txt = ["$ " + cmd] + lines
    for i, l in enumerate(txt):
        col = "#9cdcfe" if i == 0 else ("#f48771" if "plaintext_left=128" in l else "#d4d4d4")
        ax.text(0.02, 0.93 - i * 0.105, l, family="monospace", fontsize=7.6, color=col, transform=ax.transAxes, va="top")
fig, axs = plt.subplots(1, 2, figsize=(10.5, 3.0))
for ax, a, t in ((axs[0], 1, "(a) Ascon-AEAD128, reference C"), (axs[1], 3, "(b) AES-128-GCM, Mbed TLS")):
    lines = [l.rstrip() for l in open(f"logs/tamper_alg{a}.txt") if l.strip()]
    panel(ax, t, f"./run.sh tamper_alg{a}.elf", lines)
fig.tight_layout(); fig.savefig("/home/claude/kit/fig3_tamper_output.png", dpi=200)
