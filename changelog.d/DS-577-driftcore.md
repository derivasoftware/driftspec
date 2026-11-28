driftspec builds on driftcore, the drift family's language-free core (DS-569): it takes driftcore through
`cmake/fleet.cmake` by name, links it, and uses its tree-sitter runtime as the program's one runtime. Nothing calls
driftcore yet and nothing a user sees changes (DS-577).
