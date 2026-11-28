The build takes its five third-party libraries (tree-sitter, nlohmann_json, GoogleTest, CLI11, miniz) through
`cmake/fleet.cmake`, at the same versions, each pinned by its release archive and SHA256: from the group's registry
in GitLab CI, from the library's own release archive elsewhere (the first step of building on driftcore, DS-577).
Nothing a user sees changes.
