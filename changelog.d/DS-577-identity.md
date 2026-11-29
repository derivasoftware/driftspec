The identity gate runs in CI: the identity job compares every output of a merge request's ds with main's at the
merge request's base, byte for byte, over every workspace of the repository, its probes and a large generated one
(tools/identity.py, which tools/same.sh now runs), on every merge request that changes what ds is built from (DS-577).
