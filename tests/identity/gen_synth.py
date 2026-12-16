#!/usr/bin/env python3
"""Synthetic class-diagram workspaces for DS-361 (measure only).

Layout of every workspace:
  package synth
    package pP            P = 0 .. n/50 - 1   (50 classes per package)
      module mM           M = 0 .. 4          (10 classes per module)
        class Kxxxx       global index, 4 digits

Every class carries two fields (+ id: int, + name: std::string) and two
methods (+ run(n: int) -> int, + describe() -> std::string), so a box is
four member lines tall, as a small real class is.

Relations (all deterministic, seeded by n and the shape):

  sparse (a tree-ish taxonomy, about 1 relation per class)
    - class i > 0 of a module inherits, with p = 0.7, from one of the four
      classes declared just before it in the same module;
    - the first class of a module inherits, with p = 0.15, from a class of
      an earlier module of the same package;
    - with p = 0.4 one `- refs` field to another class: 75 % same module,
      20 % same package, 5 % another package.

  dense (about 5 relations per class)
    - inheritance as in sparse but p = 0.8 inside the module and p = 0.3
      for the first class of a module;
    - two `- refs` fields: 50 % same module, 35 % same package, 15 %
      another package;
    - one `- owns` field to a class of the same package with a higher index
      (no ownership cycle);
    - one method `+ take(a: X) -> int` whose parameter is another class
      (a `uses`, drawn as a dependency): 50 / 35 / 15 as the fields.

Names inside a package are bare (the one class of that name in the
package); a class of another package is written qualified,
synth@pP@mM::Kxxxx, as a real design writes it.

The diagram is CL_All { kind: class, include: synth@* }: every class, its
members shown, inside the containers of its packages and modules.

Usage: gen_synth.py OUTDIR  -> OUTDIR/{sparse,dense}-{100,200,400,800}/synth.ds

With --flat the same classes and the same relations (same seed, same targets)
are written into one package and one module, so the diagram is a single
container holding every class: the layered layout's own worst case, a shape
nobody writes past a few dozen classes (the largest real single-module class
diagram measured has 33). -> OUTDIR/flat-{sparse,dense}-N/synth.ds
"""

import os
import random
import sys

PER_MODULE = 10
MODULES_PER_PACKAGE = 5
PER_PACKAGE = PER_MODULE * MODULES_PER_PACKAGE


def where(k):
    p = k // PER_PACKAGE
    m = (k % PER_PACKAGE) // PER_MODULE
    return p, m


def name(k):
    return f"K{k:04d}"


FLAT = False


def ref(src, dst):
    """How src writes the type dst: bare inside its package, qualified outside."""
    if FLAT:
        return name(dst)
    ps, _ = where(src)
    pd, md = where(dst)
    if ps == pd:
        return name(dst)
    return f"synth@p{pd}@m{md}::{name(dst)}"


def pick(rng, k, n, same_module, same_package):
    """A target class for k: in its module, its package or anywhere else."""
    p, m = where(k)
    r = rng.random()
    module_lo = p * PER_PACKAGE + m * PER_MODULE
    package_lo = p * PER_PACKAGE
    if r < same_module:
        choices = [
            j for j in range(module_lo, module_lo + PER_MODULE) if j != k and j < n
        ]
    elif r < same_module + same_package or n <= PER_PACKAGE:
        choices = [
            j
            for j in range(package_lo, min(n, package_lo + PER_PACKAGE))
            if j != k and where(j)[1] != m
        ]
    else:
        choices = [j for j in range(n) if where(j)[0] != p]
    return rng.choice(choices)


def generate(n, shape):
    rng = random.Random(n * 10 + (1 if shape == "dense" else 0))
    dense = shape == "dense"
    p_inherit = 0.8 if dense else 0.7
    p_root = 0.3 if dense else 0.15
    classes = {}
    stats = {"inheritance": 0, "refs": 0, "owns": 0, "uses": 0}
    for k in range(n):
        p, m = where(k)
        i = k % PER_MODULE
        base = None
        if i > 0 and rng.random() < p_inherit:
            base = rng.randint(max(k - i, k - 4), k - 1)
        elif i == 0 and m > 0 and rng.random() < p_root:
            base = rng.randint(
                p * PER_PACKAGE, k - 1
            )  # an earlier module of the package
        lines = ["+ id: int", "+ name: std::string"]
        if dense:
            for f in range(2):
                t = pick(rng, k, n, 0.5, 0.35)
                lines.append(f"- refs r{f}: {ref(k, t)}")
                stats["refs"] += 1
            hi = [j for j in range(k + 1, min(n, p * PER_PACKAGE + PER_PACKAGE))]
            if hi:
                t = rng.choice(hi)
                lines.append(f"- owns part: {ref(k, t)}")
                stats["owns"] += 1
        elif rng.random() < 0.4:
            t = pick(rng, k, n, 0.75, 0.20)
            lines.append(f"- refs r0: {ref(k, t)}")
            stats["refs"] += 1
        lines.append("+ run(n: int) -> int")
        lines.append("+ describe() -> std::string")
        if dense:
            t = pick(rng, k, n, 0.5, 0.35)
            lines.append(f"+ take(a: {ref(k, t)}) -> int")
            stats["uses"] += 1
        if base is not None:
            stats["inheritance"] += 1
        classes[k] = (base, lines)
    out = [
        "// generated by gen_synth.py: %s, %d classes" % (shape, n),
        "package synth {",
    ]
    if FLAT:
        out.append("  module m0 {")
        for k in range(n):
            base, lines = classes[k]
            head = f"class {name(k)}" + (
                f" : {ref(k, base)}" if base is not None else ""
            )
            out.append(f"    {head} {{")
            out.extend(f"      {line}" for line in lines)
            out.append("    }")
        out.append("  }")
        out.append("}")
        out += ["", "diagram CL_All {", "  kind: class", "  include: synth@*", "}", ""]
        return "\n".join(out), stats
    packages = (n + PER_PACKAGE - 1) // PER_PACKAGE
    for p in range(packages):
        out.append(f"  package p{p} {{")
        for m in range(MODULES_PER_PACKAGE):
            ks = [k for k in range(n) if where(k) == (p, m)]
            if not ks:
                continue
            out.append(f"    module m{m} {{")
            for k in ks:
                base, lines = classes[k]
                head = f"class {name(k)}" + (
                    f" : {ref(k, base)}" if base is not None else ""
                )
                out.append(f"      {head} {{")
                out.extend(f"        {line}" for line in lines)
                out.append("      }")
            out.append("    }")
        out.append("  }")
    out.append("}")
    out.append("")
    out.append("diagram CL_All {")
    out.append("  kind: class")
    out.append("  include: synth@*")
    out.append("}")
    out.append("")
    return "\n".join(out), stats


def main():
    global FLAT
    root = sys.argv[1]
    FLAT = "--flat" in sys.argv[2:]
    sizes = [
        int(a) for a in os.environ.get("SYNTH_SIZES", "100,200,400,800").split(",")
    ]
    shapes = os.environ.get("SYNTH_SHAPES", "sparse,dense").split(",")
    for shape in shapes:
        for n in sizes:
            text, stats = generate(n, shape)
            d = os.path.join(root, ("flat-" if FLAT else "") + f"{shape}-{n}")
            os.makedirs(d, exist_ok=True)
            with open(os.path.join(d, "synth.ds"), "w") as f:
                f.write(text)
            total = sum(stats.values())
            print(f"{shape}-{n}: {stats} total={total} per_class={total / n:.2f}")


if __name__ == "__main__":
    main()
