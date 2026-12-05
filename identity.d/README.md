# Outputs a merge request means to change: `<KEY>.identity`

The identity job compares every output of the merge request's `ds` with main's (`tools/identity.py`).
A change meant to change an output declares it here, in a file named after its card (`DS-638.identity`):
one line per output meant to differ, its label as the job prints it, then `  # ` and one line of why.
The job passes only when the outputs that differ are exactly the declared ones, so a declaration says
what changes and nothing else can change unseen. It reads the `.identity` files the merge request adds
or changes; the others are a merged change's, and the job does not read them again.

    manual limits  # the limits page is 0.3's, not 0.2's
    manual limits --json  # the same page, as JSON

When an undeclared output differs, the job prints the lines to start from.
