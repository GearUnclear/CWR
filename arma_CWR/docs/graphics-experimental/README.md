# graphics-experimental reports

The overnight experiment swarm of 2026-11-03 (perf squad, issue #216): one switch-gated lane per idea on top of graphics-remaster 243ef1e0.

- `MORNING.md`: the summary (what landed, what is on by default, costs, what needs the owner's eye in motion).
- `xp-*.md`: lane reports kept by the integrator.
- `xp-farshade-unbuilt.patch`: the cheaper far-object shader lane. Its build and tests never ran, so it is NOT on the branch as code; apply it to a scratch worktree at 243ef1e0 to continue it.
- `h2-program-registry.patch` and `.md`: perf item H-2, one GPU program registry with parallel link. Built and passed the unit gate, no measured boot gain after W1-4; NOT on the branch as code. Applies to graphics-remaster ddac9367.
- `w2-2-wide-instanced-runs.patch` and `.md`: perf item W2-2, wider instanced runs under exact draw-state rules. Valley draws 5242 to 4638, about 0.3 ms CPU, exactness never confirmed; NOT on the branch as code. Applies to graphics-remaster 43907724.
- `ex9-gpu-autodetect.patch` and `.md`: EX9-WEAK Q-5, a GPU-aware first-boot preset. Not approved (owner question O-8a; the render-scale half landed as ec0771a8) and never built on its own; NOT on the branch as code. Applies to graphics-remaster 1b007a91.
- `surf-b-shore-distance-field.patch` and `.md`: surf lane B, coast-parallel surf from a shore distance field. Not chosen (the owner picked lanes A and E); NOT on the branch as code. Applies to graphics-remaster 1b007a91.
- `surf-d-vertex-swash.patch` and `.md`: surf lane D, a fine sea patch whose vertices move the waterline. Not chosen (the owner picked lanes A and E); NOT on the branch as code. Applies to graphics-remaster 1b007a91.

Every experiment sits behind a `POSEIDON_XP_*` switch and is off by default, except xp-cputhreads (pixel-identical, 0.8 to 1.0 ms less CPU work).
