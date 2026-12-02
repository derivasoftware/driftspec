---
id: BOK-00007-1
type: guide
title: A rule is answered from its most selective literal, and its verdict never depends on that order
tags:
  - rules
  - performance
  - check
---

# A rule is answered from its most selective literal, and its verdict never depends on that order

A rule is a body of literals over the facts: what it ranges over, what it keeps (`where`), and what it says
(`never` or `holds`). The answer is a set, so the evaluator may take the literals in any order it likes. The time it
takes does depend on that order, by orders of magnitude.

This guide explains what the evaluator does about that, why, and what it must never do as a result. The requirements
are REQ-00348-1 and REQ-00349-1, and the constraint CST-00015-1 (DS-707).

## Walking the ranges is the expensive order

The plain way to decide a rule is to walk every binding of its ranges, keep those the `where` answers, and ask the
claim of each one.

`for class c in driftspec@drift@ds, class x in driftspec@drift@ds` binds 371 × 371 = 137,000 pairs on driftspec's
own design. The claim, `never depends(c, x)`, holds for about a thousand of them.

Measured in DS-704, four rules written this way took 150 of the 227 ms the rules cost. The facts were small; the time
went on walking pairs the claim rules out at once.

## A never rule is answered from its claim's side

A `never` rule is broken only where its claim has an answer, so its breaches are found by solving the ranges, the
`where` and the claim as one body. Each step takes the cheapest literal that can be answered:

1. a test (a comparison, a negation, a kind or relation with both ends bound), which only prunes;
2. a lookup from what is already bound, which makes a few answers;
3. a generator, starting from the one with the fewest facts.

The evaluator does this only when it is cheaper: when the smallest relation or definition the claim or `where` reads
has fewer facts than the bindings the ranges make. A rule whose range is a handful of entities in a small box is still
walked; there, the walk is the cheap side.

Measured on `ds check` over driftspec's design:

| | before | after |
|---|---|---|
| instructions, whole run | 3,538 M | 2,494 M (−29.5%) |
| evaluating the rules | 1,652 M | 596 M |
| the heaviest rule | 86 ms | 8 ms |

## A box is counted too

`x in s`, with `s` known, walks everything `s` holds. The evaluator used to take that as the dearest step of all,
however small `s` was, and started from a relation of hundreds of pairs instead. The facts now count what each box
holds at any depth (REQ-00717-1), and the step costs that count (REQ-00718-1, DS-766).

Measured on `ds check` over driftspec's design at `-j1`: 2,112.7 M instructions before, 1,701.5 M after (−19.5%).

## What it must never change

**The verdict.** The breaches, their witnesses, their order, and the words of each finding are those that walking the
ranges gives (CST-00015-1). So the other order is used only to find which subjects break the rule. Each subject is then
reported as the walk reports it, its witness solved the way the walk solves it. The identity gate and an integration
test hold that.

**A comparison binds nothing** (REQ-00349-1).

- `b.visibility = "-"` reads a field of what `b` is bound to. Walking the ranges binds `b` first, so the comparison
  never meets an unbound `b`.
- Solved from the claim's side, it can: the comparison is answerable at once, because one side is a value. Taken then,
  it bound `b` to the text `"-"`, which no call reaches, and the rule went silent.
- So a literal that reads a field of a variable waits until that variable is bound.

The identity gate did not catch this: none of its workspaces has a `never` rule that compares a field in its `where`
and breaks. An engine principle test did. Two unit tests and an integration test now hold it.

## When this applies elsewhere

Any engine that answers a conjunctive query over facts meets the same choice: walk the ranges the author wrote, or
start from the fewest facts. The lessons carry over:

- **Choose by counting, not by writing order.** Count the answers a literal makes from what is bound: what a step
  produces decides the next step's work, more than what the step itself scans.
- **Keep the answer independent of the order.** Change only how the set is found, never the order in which it is
  reported or which witness is named.
- **A literal that reads through a variable** (a field, a property) waits for that variable, whatever its form says
  about readiness.
