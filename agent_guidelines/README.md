# Agent guidelines

Short notes for AI agents, and for people, working in this repository. Each file
covers one topic: what goes wrong, why it happens, and what to do about it. They
add to the two `CLAUDE.md` files (repo root and `arma_CWR/`), which stay the
main guide.

| File | Topic |
| --- | --- |
| [flashing-main-menu.md](flashing-main-menu.md) | The main menu flickers during a `tri` mission run: the test mission never booted. How to find the reason and avoid it. |
| [static-prop-positions.md](static-prop-positions.md) | `getPos` on a static prop does not return the `setPos` point. What each command means, and how to place, swing and move props safely. |

When you add a file: one finding per file, the date it was verified, code cited
as `path:line`, and a clear line between what was observed and what was
inferred. No em dashes.
