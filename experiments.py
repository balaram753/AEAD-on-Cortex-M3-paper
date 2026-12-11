#!/usr/bin/env python3
"""Run every experiment for the AEAD-on-Cortex-M3 study and save results/results.json."""
import json, os, re, subprocess
from concurrent.futures import ThreadPoolExecutor

FW = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(FW, "out")
os.makedirs(OUT, exist_ok=True)
ALGS = {1: "Ascon-AEAD128 (ref C)", 2: "Ascon-AEAD128 (ARMv7-M opt)",
        3: "AES-128-GCM (Mbed TLS)", 4: "ChaCha20-Poly1305 (Mbed TLS)"}
SIZES = [16, 32, 64, 256, 1024]
OPTS = ["-O0", "-O1", "-O2", "-O3", "-Os"]
ITER = 10


def build_run(alg, mode, op, ptlen, it, opt):
    tag = f"a{alg}_m{mode}_o{op}_p{ptlen}_i{it}{opt}"
    elf = os.path.join(OUT, tag + ".elf")
    subprocess.run([os.path.join(FW, "build.sh"), elf, str(alg), str(mode), str(op), str(ptlen), str(it), opt],
                   cwd=FW, check=True, capture_output=True)
    r = subprocess.run([os.path.join(FW, "run.sh"), elf], cwd=FW, capture_output=True, text=True)
    txt = r.stdout
    insns = int(re.search(r"INSNS (\d+)", txt).group(1))
    code = int(re.search(r"EXIT (\d+)", txt).group(1))
    return {"elf": elf, "out": txt, "insns": insns, "exit": code}


def size_of(elf):
    t = subprocess.run(["arm-none-eabi-size", "-A", elf], capture_output=True, text=True).stdout
    sec = {m.group(1): int(m.group(2)) for m in re.finditer(r"^(\.\w+)\s+(\d+)", t, re.M)}
    return {"text": sec.get(".text", 0), "data": sec.get(".data", 0), "bss": sec.get(".bss", 0)}


def per_op(alg, op, ptlen, opt):
    base = build_run(alg, 2, op, ptlen, 0, opt)
    run = build_run(alg, 2, op, ptlen, ITER, opt)
    assert base["exit"] == 0 and run["exit"] == 0, (alg, op, ptlen, opt, run["out"])
    return (run["insns"] - base["insns"]) / ITER


def main():
    res = {"algs": ALGS, "iter": ITER, "adlen": 16}
    pool = ThreadPoolExecutor(2)

    # E1: known-answer tests at every optimisation level
    kat = {}
    for opt in OPTS:
        for a in ALGS:
            r = build_run(a, 1, 0, 64, 0, opt)
            m = re.search(r"KAT total=(\d+) fail=(\d+)", r["out"])
            kat[f"{a}{opt}"] = {"total": int(m.group(1)), "fail": int(m.group(2))}
    res["kat"] = kat

    # E2: instructions per operation vs payload size at -O2 (encrypt, decrypt)
    jobs = {(a, op, n): pool.submit(per_op, a, op, n, "-O2") for a in ALGS for op in (0, 1) for n in SIZES}
    res["perf"] = {f"{a}_{op}_{n}": f.result() for (a, op, n), f in jobs.items()}
    # repeatability: one configuration measured a second time
    res["repeat_check"] = {f"{a}": per_op(a, 0, 64, "-O2") == res["perf"][f"{a}_0_64"] for a in ALGS}
    # key setup cost (only Mbed TLS has a separate key schedule / context set-up)
    res["setkey"] = {f"{a}": per_op(a, 2, 64, "-O2") for a in (3, 4)}

    # E3: optimisation level vs code size and speed (64-byte encrypt)
    jobs = {(a, o): pool.submit(per_op, a, 0, 64, o) for a in ALGS for o in OPTS}
    res["opt_perf"] = {f"{a}{o}": f.result() for (a, o), f in jobs.items()}
    size = {}
    for o in OPTS:
        base = size_of(build_run(0, 0, 0, 64, 0, o)["elf"])
        for a in ALGS:
            s = size_of(build_run(a, 0, 0, 64, 0, o)["elf"])
            size[f"{a}{o}"] = {k: s[k] - base[k] for k in s}
    res["size"] = size

    # E4: stack high-water mark by stack painting in QEMU
    stack = {}
    for o in ("-O2", "-Os"):
        for a in ALGS:
            out = build_run(a, 3, 0, 64, 0, o)["out"]
            stack[f"{a}{o}"] = {"enc": int(re.search(r"STACK enc=(\d+)", out).group(1)),
                                "dec": int(re.search(r"STACK dec=(\d+)", out).group(1))}
    res["stack"] = stack

    # E5: single-bit tamper campaign
    tamper = {}
    for a in ALGS:
        out = build_run(a, 4, 0, 64, 0, "-O2")["out"]
        d = {m.group(1): {"trials": int(m.group(2)), "rejected": int(m.group(3)), "plaintext_left": int(m.group(4))}
             for m in re.finditer(r"TAMPER (\w+) trials=(\d+) rejected=(\d+) plaintext_left=(\d+)", out)}
        d["untampered_accepted"] = int(re.search(r"untampered_accepted=(\d+)", out).group(1))
        tamper[f"{a}"] = d
    res["tamper"] = tamper

    os.makedirs(os.path.join(FW, "results"), exist_ok=True)
    json.dump(res, open(os.path.join(FW, "results", "results.json"), "w"), indent=1)
    print(json.dumps(res, indent=1))


if __name__ == "__main__":
    main()
